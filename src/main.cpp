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
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("RequestDefaultAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[joyconSpoofer] bluetooth power on");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth power on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[joyconSpoofer] bluetooth discoverable on");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth discoverable on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[joyconSpoofer] bluetooth pariable on");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth pariable on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue(bluezProfile.getName());
		std::println("[joyconSpoofer] bluetooth alias \"{}\"", bluezProfile.getName());
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth alias \"{}\"", bluezProfile.getName());
		printSdbusError(error);
	}

	std::future<L2capFileDescriptors> futureL2capFDs = std::async(getBluetoothL2capSocketFileDescriptors);

	try
	{
		bluezProfileManagerProxy->callMethod("RegisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			.withArguments(bluezProfile.getObjectPath(), bluezProfile.getRandomUUID(), bluezProfile.getOptions());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	//"https://github.com/mart1nro/joycontrol/issues/8"
	std::this_thread::sleep_for(std::chrono::seconds(1)); //hack. Wait, otherwise other dbus class reset device class
	if(setBluetoothClassOfDevice(0x002508))
	{
		std::println("[joyconSpoofer] bluetooth device class change to Gamepad/Joystick");
	} else
	{
		std::println(stderr, "[joyconSpoofer] failed to bluetooth device class change to Gamepad/Joystick");
	}

	systemBusConnection->enterEventLoopAsync();

	std::string getlineString;
	std::println("type \"quit\" or \"exit\" to safely exit program");
	std::print("[joyconSpoofer] > ");
	while(std::getline(std::cin, getlineString))
	{
		sigintTwice = false;
		if
		(
			getlineString.find("quit") != std::string::npos ||
			getlineString.find("exit") != std::string::npos
		)
		{
			std::println("[joyconSpoofer] exiting...");
			systemBusConnection->leaveEventLoop();
			break;
		} else if(getlineString.find("help") != std::string::npos)
		{
			std::println();
			std::println("type \"quit\" or \"exit\" to safely exit program");
			std::print("[joyconSpoofer] > ");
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
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("UnregisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue("");
		std::println("[joyconSpoofer] bluetooth alias reset");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth alias reset");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[joyconSpoofer] bluetooth discoverable off");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth discoverable off");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[joyconSpoofer] bluetooth pairable off");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth pairable off");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[joyconSpoofer] bluetooth power off");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth power off");
		printSdbusError(error);
	}

	close(futureL2capFDs.get().controlSocket);
	close(futureL2capFDs.get().interruptSocket);
	close(futureL2capFDs.get().controlSocketConnection);
	close(futureL2capFDs.get().interruptSocketConnection);

	std::println("[joyconSpoofer] done.");
	return 0;
}
