#include "BluezDbus.hpp"

#include <memory>
#include <fstream>
#include <string>
#include <thread>
#include <sdbus-c++/sdbus-c++.h>

#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include "BluezAgent.hpp"
#include "BluezProfile.hpp"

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
		messageQueue.queueMessage(std::format("{} RegisterAgent", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to RegisterAgent", printPrefix));
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("RequestDefaultAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent->getObjectPath());
		messageQueue.queueMessage(std::format("{} RequestDefaultAgent", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to RequestDefaultAgent", printPrefix));
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(true);
		messageQueue.queueMessage(std::format("{} bluetooth power on", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth power on", printPrefix));
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue(bluezProfile->getName());
		messageQueue.queueMessage(std::format("{} bluetooth alias \"{}\"", printPrefix, bluezProfile->getName()));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth alias \"{}\"", printPrefix, bluezProfile->getName()));
		printSdbusError(error);
	}

	try
	{
		bluezProfileManagerProxy->callMethod("RegisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			//.withArguments(bluezProfile->getObjectPath(), bluezProfile->getRandomUUID(), bluezProfile->getOptions());
			.withArguments(bluezProfile->getObjectPath(), bluezProfile->getControllerUUID(), bluezProfile->getOptions());
		messageQueue.queueMessage(std::format("{} RegisterProfile", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to RegisterProfile", printPrefix));
		printSdbusError(error);
	}

	try
	{
		std::vector<std::string> advertisedSdpRecordUUIDs = bluezAdapterProxy->getProperty("UUIDs")
			.onInterface(bluezAdapterInterfaceName)
			.get<std::vector<std::string>>();
		messageQueue.queueMessage(std::format("{} advertised SDP Record UUIDs:", printPrefix));
		for(size_t x = 0; x < advertisedSdpRecordUUIDs.size(); ++x)
		{
			messageQueue.queueMessage(std::format("{} {}", printPrefix, advertisedSdpRecordUUIDs.at(x)));
		}
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to get sdpRecordUUIDs", printPrefix));
		printSdbusError(error);
	}

	std::this_thread::sleep_for(std::chrono::milliseconds(200)); //hack. Wait, otherwise other dbus calls reset device class for some reason
	if(setBluetoothClassOfDeviceToGamepadJoystick())
	{
		messageQueue.queueMessage(std::format("[joyconSpoofer] bluetooth device class change to Gamepad/Joystick"));
	} else
	{
		messageQueue.queueMessage(std::format("[joyconSpoofer] failed to bluetooth device class change to Gamepad/Joystick"));
	}
}

BluezDbus::~BluezDbus()
{
	try
	{
		bluezProfileManagerProxy->callMethod("UnregisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			.withArguments(bluezProfile->getObjectPath());
		messageQueue.queueMessage(std::format("{} UnregisterProfile", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to UnregisterProfile", printPrefix));
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("UnregisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent->getObjectPath());
		messageQueue.queueMessage(std::format("{} UnregisterAgent", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to UnregisterAgent", printPrefix));
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue("");
		messageQueue.queueMessage(std::format("{} bluetooth alias reset", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth alias reset", printPrefix));
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(false);
		messageQueue.queueMessage(std::format("{} bluetooth discoverable off", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth discoverable off", printPrefix));
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(false);
		messageQueue.queueMessage(std::format("{} bluetooth pairable off", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth pairable off", printPrefix));
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(false);
		messageQueue.queueMessage(std::format("{} bluetooth power off", printPrefix));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth power off", printPrefix));
		printSdbusError(error);
	}

	systemBusConnection->leaveEventLoop();
	messageQueue.queueMessage(std::format("{} BluezDbus Destroyed!", printPrefix));
}

bool BluezDbus::setDiscoverable(bool on)
{
	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(on);
		messageQueue.queueMessage(std::format("{} bluetooth discoverable {}", printPrefix, on ? "on" : "off"));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth discoverable {}", printPrefix, on ? "on" : "off"));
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
		messageQueue.queueMessage(std::format("{} bluetooth pairable {}", printPrefix, on ? "on" : "off"));
	} catch(sdbus::Error& error)
	{
		messageQueue.queueMessage(std::format("{} failed to bluetooth pairable off {}", printPrefix, on ? "on" : "off"));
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
				messageQueue.queueMessage(std::format("{} removed device {}", printPrefix, it->first.c_str()));
			} catch(sdbus::Error& error)
			{
				messageQueue.queueMessage(std::format("{} failed to remove device {}", printPrefix, it->first.c_str()));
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
				messageQueue.queueMessage(std::format("{} failed to get device Address", printPrefix));
				printSdbusError(error);
			}
			try
			{
				deviceProxy->setProperty("Trusted").onInterface(bluezDeviceInterfaceName).toValue(true);
			} catch(sdbus::Error& error)
			{
				messageQueue.queueMessage(std::format("{} failed to trust device {}", printPrefix, connectedDeviceMac));
				printSdbusError(error);
			}
			break;
		}
	}

	std::fstream write;
	write.open(pairedSavedSwitchMacFilePath, std::fstream::out | std::fstream::trunc);
	if(write.fail())
	{
		messageQueue.queueMessage(std::format("{} failed to write to \"{}\"", printPrefix, pairedSavedSwitchMacFilePath));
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
		messageQueue.queueMessage(std::format("failed to open HCI device to set classOfDevice"));
		return false;
	}

	if(hci_write_class_of_dev(deviceSocket, gamepadJoystickBluetoothClass, 1000) < 0)
	{
		messageQueue.queueMessage(std::format("failed to set HCI device to device class {}", gamepadJoystickBluetoothClass));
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
		messageQueue.queueMessage(std::format("{} failed to GetManagedObjects", printPrefix));
		printSdbusError(error);
		return false;
	}
	return true;
}

void BluezDbus::printSdbusError(sdbus::Error& error)
{
	MessageQueue& messageQueue = MessageQueue::getInstance();
	messageQueue.queueMessage
	(
		std::format
		(
			"{} ERROR\nmessage: {}\nname: {}\nisValid: {}\nwhat: {}", printPrefix,
			error.getMessage(),
			error.getName(),
			error.isValid(),
			error.what()
		)
	);
}
