#include "BluezDbus.hpp"

#include <memory>
#include <print>
#include <fstream>
#include <sdbus-c++/sdbus-c++.h>

#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>
#include <string>
#include <thread>

#include "BluezAgent.hpp"
#include "BluezProfile.hpp"
#include "bluetoothSocket.h"

BluezDbus::BluezDbus(std::string registerProfileName)
{
	systemBusConnection = sdbus::createSystemBusConnection();

	bluezAdapterProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezAdapterObjectPath);
	bluezAgentManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezAgentManagerObjectPath);
	bluezProfileManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezProfileManagerObjectPath);
	freedesktopObjectManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, freedesktopObjectManagerObjectPath);

	bluezAgent = std::make_unique<BluezAgent>(*systemBusConnection);
	bluezProfile = std::make_unique<BluezProfile>(*systemBusConnection, registerProfileName);

	systemBusConnection->enterEventLoopAsync();

	try
	{
		bluezAgentManagerProxy->callMethod("RegisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent->getObjectPath(), bluezAgent->getCapability());
		std::println("{} RegisterAgent", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to RegisterAgent", printPrefix);
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("RequestDefaultAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent->getObjectPath());
		std::println("{} RequestDefaultAgent", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to RequestDefaultAgent", printPrefix);
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("{} bluetooth power on", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth power on", printPrefix);
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue(bluezProfile->getName());
		std::println("{} bluetooth alias \"{}\"", printPrefix, bluezProfile->getName());
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth alias \"{}\"", printPrefix, bluezProfile->getName());
		printSdbusError(error);
	}

	try
	{
		bluezProfileManagerProxy->callMethod("RegisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			//.withArguments(bluezProfile->getObjectPath(), bluezProfile->getRandomUUID(), bluezProfile->getOptions());
			.withArguments(bluezProfile->getObjectPath(), bluezProfile->getControllerUUID(), bluezProfile->getOptions());
		std::println("{} RegisterProfile", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to RegisterProfile", printPrefix);
		printSdbusError(error);
	}

	try
	{
		std::vector<std::string> advertisedSdpRecordUUIDs = bluezAdapterProxy->getProperty("UUIDs")
			.onInterface(bluezAdapterInterfaceName)
			.get<std::vector<std::string>>();
		std::println("{} advertised SDP Record UUIDs:", printPrefix);
		for(size_t x = 0; x < advertisedSdpRecordUUIDs.size(); ++x)
		{
			std::println("{} {}", printPrefix, advertisedSdpRecordUUIDs.at(x));
		}
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to get sdpRecordUUIDs", printPrefix);
		printSdbusError(error);
	}

	std::this_thread::sleep_for(std::chrono::milliseconds(200)); //hack. Wait, otherwise other dbus calls reset device class for some reason
	if(setBluetoothClassOfDeviceToGamepadJoystick())
	{
		std::println("[joyconSpoofer] bluetooth device class change to Gamepad/Joystick");
	} else
	{
		std::println(stderr, "[joyconSpoofer] failed to bluetooth device class change to Gamepad/Joystick");
	}
}

BluezDbus::~BluezDbus()
{
	try
	{
		bluezProfileManagerProxy->callMethod("UnregisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			.withArguments(bluezProfile->getObjectPath());
		std::println("{} UnregisterProfile", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to UnregisterProfile", printPrefix);
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("UnregisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent->getObjectPath());
		std::println("{} UnregisterAgent", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to UnregisterAgent", printPrefix);
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue("");
		std::println("{} bluetooth alias reset", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth alias reset", printPrefix);
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("{} bluetooth discoverable off", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth discoverable off", printPrefix);
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("{} bluetooth pairable off", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth pairable off", printPrefix);
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("{} bluetooth power off", printPrefix);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth power off", printPrefix);
		printSdbusError(error);
	}

	systemBusConnection->leaveEventLoop();
}

bool BluezDbus::setDiscoverable(bool on)
{
	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(on);
		std::println("{} bluetooth discoverable {}", printPrefix, on ? "on" : "off");
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth discoverable {}", printPrefix, on ? "on" : "off");
		printSdbusError(error);
		return false;
	}
	return true;
}

bool BluezDbus::setPairable(bool on)
{
	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(on);
		std::println("{} bluetooth pairable {}", printPrefix, on ? "on" : "off");
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to bluetooth pairable off {}", printPrefix, on ? "on" : "off");
		printSdbusError(error);
		return false;
	}
	return true;
}

bool BluezDbus::removeAllSavedDevices()
{
	ManagedObjects managedObjects;
	if(!getManagedObjects(managedObjects))
	{
		return false;
	}

	std::string connectedDeviceMac;
	for
	(
		ManagedObjects::iterator it = managedObjects.begin();
		it != managedObjects.end();
		++it
	)
	{
		if(it->second.count(bluezDeviceInterfaceName))
		{
			try
			{
				bluezAdapterProxy->callMethod("RemoveDevice")
					.onInterface(bluezAdapterInterfaceName)
					.withArguments(it->first);
				std::println("{} removed device {}", printPrefix, it->first.c_str());
			} catch(sdbus::Error& error)
			{
				std::println("{} failed to remove device {}", printPrefix, it->first.c_str());
				printSdbusError(error);
				return false;
			}
			break;
		}
	}

	return true;
}

std::string BluezDbus::getTrustAndSaveConnectedDeviceMac()
{
	ManagedObjects managedObjects;
	if(!getManagedObjects(managedObjects))
	{
		return "";
	}

	std::string connectedDeviceMac;
	for
	(
		ManagedObjects::iterator it = managedObjects.begin();
		it != managedObjects.end();
		++it
	)
	{
		if(it->second.count(bluezDeviceInterfaceName))
		{
			std::unique_ptr<sdbus::IProxy> deviceProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, it->first);
			try
			{
				connectedDeviceMac = deviceProxy->getProperty("Address").onInterface(bluezDeviceInterfaceName).get<std::string>();
			} catch(sdbus::Error& error)
			{
				std::println("{} failed to get device Address", printPrefix);
				printSdbusError(error);
			}
			try
			{
				deviceProxy->setProperty("Trusted").onInterface(bluezDeviceInterfaceName).toValue(true);
			} catch(sdbus::Error& error)
			{
				std::println("{} failed to trust device {}", printPrefix, connectedDeviceMac);
				printSdbusError(error);
			}
			break;
		}
	}

	std::fstream write;
	write.open(pairedSavedSwitchMacFilePath, std::fstream::out | std::fstream::trunc);
	if(write.fail())
	{
		std::println(stderr, "{} failed to write to \"{}\"", printPrefix, pairedSavedSwitchMacFilePath);
	} else
	{
		write << connectedDeviceMac;
	}

	return connectedDeviceMac;
}

std::string BluezDbus::getSavedPairedSwitchMacFilePath()
{
	return pairedSavedSwitchMacFilePath;
}

bool BluezDbus::setBluetoothClassOfDeviceToGamepadJoystick()
{
	const int gamepadJoystickBluetoothClass = 0x002508; //joycons???
	//const int gamepadJoystickBluetoothClass = 0x002504; //pro-controller???

	int deviceId = hci_get_route(NULL);
	int deviceSocket = hci_open_dev(deviceId);
	if(deviceId < 0 || deviceSocket < 0)
	{
		std::println(stderr, "failed to open HCI device to set classOfDevice");
		return false;
	}

	if(hci_write_class_of_dev(deviceSocket, gamepadJoystickBluetoothClass, 1000) < 0)
	{
		std::println(stderr, "failed to set HCI device to device class {}", gamepadJoystickBluetoothClass);
		close(deviceSocket);
		return false;
	}

	close(deviceSocket);
	return true;
}

bool BluezDbus::getManagedObjects(ManagedObjects& managedObjects)
{
	try
	{
		freedesktopObjectManagerProxy->callMethod("GetManagedObjects")
			.onInterface(freedesktopObjectManagerInterfaceName)
			.storeResultsTo(managedObjects);
	} catch(sdbus::Error& error)
	{
		std::println("{} failed to GetManagedObjects", printPrefix);
		printSdbusError(error);
		return false;
	}
	return true;
}

void BluezDbus::printSdbusError(sdbus::Error& error)
{
	std::println(stderr, "ERROR");
	std::print(stderr, "message: {}", error.getMessage()); //.getMessage() appends newline
	std::println(stderr, "name: {}", error.getName());
	std::println(stderr, "isValid: {}", error.isValid());
	std::println(stderr, "what: {}", error.what());
}
