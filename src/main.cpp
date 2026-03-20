#include <iostream>
#include <memory>
#include <print>
#include <cstdlib>
#include <thread>
#include <signal.h>

#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include <sdbus-c++/sdbus-c++.h>

#include "BluezProfile.hpp"
#include "BluezAgent.hpp"
#include "bluetoothSocket.h"
#include "controllerCommunication.hpp"

bool setBluetoothClassOfDevice(uint32_t classOfDevice)
{
	int deviceId = hci_get_route(NULL);
	int deviceSocket = hci_open_dev(deviceId);
	if(deviceId < 0 || deviceSocket < 0)
	{
		std::println(stderr, "failed to open HCI device to set classOfDevice");
		return false;
	}

	if(hci_write_class_of_dev(deviceSocket, classOfDevice, 1000) < 0)
	{
		std::println(stderr, "failed to set HCI device to device class {}", classOfDevice);
		close(deviceSocket);
		return false;
	}

	close(deviceSocket);
	return true;
}

void printSdbusError(sdbus::Error& error)
{
	std::println(stderr, "ERROR");
	std::print(stderr, "message: {}", error.getMessage()); //.getMessage() appends newline
	std::println(stderr, "name: {}", error.getName());
	std::println(stderr, "isValid: {}", error.isValid());
	std::println(stderr, "what: {}", error.what());
}

static bool sigintTwice = false;
void signalHandle(int sig)
{
	if(sigintTwice)
	{
		exit(EXIT_FAILURE);
	} else
	{
		std::println("press ctrl-c one more time to exit");
		sigintTwice = true;
	}
}

int main()
{
	if(geteuid() != 0)
	{
		std::println(stderr, "[joyconSpoofer] must be run as root!");
		exit(EXIT_FAILURE);
	}

	signal(SIGINT, signalHandle);

	std::unique_ptr<sdbus::IConnection> systemBusConnection = sdbus::createSystemBusConnection();

	sdbus::ServiceName bluezGenericServiceName{"org.bluez"};

	sdbus::InterfaceName bluezAdapterInterfaceName{"org.bluez.Adapter1"};
	sdbus::ObjectPath bluezAdapterObjectPath{"/org/bluez/hci0"};
	std::unique_ptr<sdbus::IProxy> bluezAdapterProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezAdapterObjectPath);

	sdbus::InterfaceName bluezAgentManagerInterfaceName{"org.bluez.AgentManager1"};
	sdbus::ObjectPath bluezAgentManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezAgentManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezAgentManagerObjectPath);

	BluezAgent bluezAgent(*systemBusConnection);

	sdbus::InterfaceName bluezProfileManagerInterfaceName{"org.bluez.ProfileManager1"};
	sdbus::ObjectPath bluezProfileManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezProfileManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezProfileManagerObjectPath);

	BluezProfile bluezProfile(*systemBusConnection);

	try
	{
		bluezAgentManagerProxy->callMethod("RegisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath(), bluezAgent.getCapability());
		std::println("[sdbus-cpp] RegisterAgent");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to RegisterAgent");
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("RequestDefaultAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath());
		std::println("[sdbus-cpp] RequestDefaultAgent");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to RequestDefaultAgent");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[sdbus-cpp] bluetooth power on");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to bluetooth power on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[sdbus-cpp] bluetooth discoverable on");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to bluetooth discoverable on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue(bluezProfile.getName());
		std::println("[sdbus-cpp] bluetooth alias \"{}\"", bluezProfile.getName());
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to bluetooth alias \"{}\"", bluezProfile.getName());
		printSdbusError(error);
	}

	try
	{
		bluezProfileManagerProxy->callMethod("RegisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			.withArguments(bluezProfile.getObjectPath(), bluezProfile.getRandomUUID(), bluezProfile.getOptions());
		std::println("[sdbus-cpp] RegisterProfile");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to RegisterProfile");
		printSdbusError(error);
	}

	std::this_thread::sleep_for(std::chrono::seconds(1)); //hack. Wait, otherwise other dbus class reset device class
	if(setBluetoothClassOfDevice(0x002508))
	{
		std::println("[joyconSpoofer] bluetooth device class change to Gamepad/Joystick");
	} else
	{
		std::println(stderr, "[joyconSpoofer] failed to bluetooth device class change to Gamepad/Joystick");
	}

	systemBusConnection->enterEventLoopAsync();

	std::unique_ptr<std::thread> controllerCommunicationThreadPtr;
	std::atomic<bool> controllerCommunicationThreadLoopShouldRun = true;
	L2capFileDescriptors l2capFDs;

	std::string getlineString;
	std::println("type \"quit\" or \"exit\" to safely exit program");
	std::print("[joyconSpoofer] > ");
	while(std::getline(std::cin, getlineString))
	{
		sigintTwice = false;
		if(getlineString.find("help") != std::string::npos)
		{
			std::println("type \"quit\" or \"exit\" to safely exit program");
			std::println("type \"connect\" to start connecting to previously paired switch");
			std::println("type \"pair\" to start pairing controller");
			std::println("type \"status\" to check spoofed controller status");
			std::print("[joyconSpoofer] > ");
		} else if
		(
			getlineString.find("quit") != std::string::npos ||
			getlineString.find("exit") != std::string::npos
		)
		{
			std::println("[joyconSpoofer] exiting...");
			systemBusConnection->leaveEventLoop();
			controllerCommunicationThreadLoopShouldRun = false;
			break;
		} else if(getlineString.find("connect") != std::string::npos)
		{
			const int connectingTimeoutSeconds = 15;
			const int connectingTimeoutMicroseconds = 0;
			l2capFDs = getBluetoothL2capSocketFileDescriptors(connectingTimeoutSeconds, connectingTimeoutMicroseconds);
			if
			(
				l2capFDs.controlSocket < 0 ||
				l2capFDs.interruptSocket < 0 ||
				l2capFDs.controlSocketConnection < 0 ||
				l2capFDs.interruptSocketConnection < 0
			)
			{
				std::println("connecting failed");
				std::println("either timed-out after {} seconds and {} microseconds, or error opening L2CAP sockets", connectingTimeoutSeconds, connectingTimeoutMicroseconds);
			} else
			{
				std::println("[joyconSpoofer] successfully connected");
				controllerCommunicationThreadPtr = std::make_unique<std::thread>(controllerCommunicationLoop, std::ref(controllerCommunicationThreadLoopShouldRun), l2capFDs);
			}
		} else if(getlineString.find("pair") != std::string::npos)
		{
			const int pairingTimeoutSeconds = 15;
			const int pairingTimeoutMicroseconds = 0;
			std::println("pairing...");
			std::println("pairing timeout set to: {} seconds, {} microseconds", pairingTimeoutSeconds, pairingTimeoutMicroseconds);
			try
			{
				bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(true);
				std::println("[sdbus-cpp] bluetooth pariable on");
			} catch(sdbus::Error& error)
			{
				std::println("[sdbus-cpp] failed to bluetooth pariable on");
				printSdbusError(error);
			}
			l2capFDs = getBluetoothL2capSocketFileDescriptors(pairingTimeoutSeconds, pairingTimeoutMicroseconds);
			if
			(
				l2capFDs.controlSocket < 0 ||
				l2capFDs.interruptSocket < 0 ||
				l2capFDs.controlSocketConnection < 0 ||
				l2capFDs.interruptSocketConnection < 0
			)
			{
				std::println("pairing failed");
				std::println("either timed-out after {} seconds and {} microseconds, or error opening L2CAP sockets", pairingTimeoutSeconds, pairingTimeoutMicroseconds);
				try
				{
					bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(false);
					std::println("[sdbus-cpp] bluetooth pariable off");
				} catch(sdbus::Error& error)
				{
					std::println("[sdbus-cpp] failed to bluetooth pariable off");
					printSdbusError(error);
				}
			} else
			{
				std::println("[joyconSpoofer] successfully paired");
				controllerCommunicationThreadPtr = std::make_unique<std::thread>(controllerCommunicationLoop, std::ref(controllerCommunicationThreadLoopShouldRun), l2capFDs);
			}
		} else
		{
			std::println("uknown command");
		}
		std::print("[joyconSpoofer] > ");
	}

	try
	{
		bluezProfileManagerProxy->callMethod("UnregisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			.withArguments(bluezProfile.getObjectPath());
		std::println("[sdbus-cpp] UnregisterProfile");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to UnregisterProfile");
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("UnregisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath());
		std::println("[sdbus-cpp] UnregisterAgent");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to UnregisterAgent");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue("");
		std::println("[sdbus-cpp] bluetooth alias reset");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to bluetooth alias reset");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[sdbus-cpp] bluetooth discoverable off");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to bluetooth discoverable off");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[sdbus-cpp] bluetooth pairable off");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to bluetooth pairable off");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[sdbus-cpp] bluetooth power off");
	} catch(sdbus::Error& error)
	{
		std::println("[sdbus-cpp] failed to bluetooth power off");
		printSdbusError(error);
	}

	if(l2capFDs.controlSocket >= 0)
	{
		close(l2capFDs.controlSocket);
	}
	if(l2capFDs.interruptSocket >= 0)
	{
		close(l2capFDs.interruptSocket);
	}
	if(l2capFDs.controlSocketConnection >= 0)
	{
		close(l2capFDs.controlSocketConnection);
	}
	if(l2capFDs.interruptSocketConnection >= 0)
	{
		close(l2capFDs.interruptSocketConnection);
	}

	std::println("[joyconSpoofer] done.");
	return 0;
}
