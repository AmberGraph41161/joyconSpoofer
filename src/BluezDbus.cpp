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
	systemBusConnection_ = sdbus::createSystemBusConnection();

	bluezAdapterProxy_ = sdbus::createProxy(*systemBusConnection_, bluezGenericServiceName_, bluezAdapterObjectPath_);
	bluezAgentManagerProxy_ = sdbus::createProxy(*systemBusConnection_, bluezGenericServiceName_, bluezAgentManagerObjectPath_);
	bluezProfileManagerProxy_ = sdbus::createProxy(*systemBusConnection_, bluezGenericServiceName_, bluezProfileManagerObjectPath_);
	freedesktopObjectManagerProxy_ = sdbus::createProxy(*systemBusConnection_, bluezGenericServiceName_, freedesktopObjectManagerObjectPath_);

	bluezAgent_ = std::make_unique<BluezAgent>(*systemBusConnection_);
	bluezProfile_ = std::make_unique<BluezProfile>(*systemBusConnection_, registerProfileName);

	systemBusConnection_->enterEventLoopAsync();

	try
	{
		bluezAgentManagerProxy_->callMethod("RegisterAgent")
			.onInterface(bluezAgentManagerInterfaceName_)
			.withArguments(bluezAgent_->getObjectPath(), bluezAgent_->getCapability());
		messageQueue_.queueMessage(std::format("{} RegisterAgent", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to RegisterAgent", printPrefix_));
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy_->callMethod("RequestDefaultAgent")
			.onInterface(bluezAgentManagerInterfaceName_)
			.withArguments(bluezAgent_->getObjectPath());
		messageQueue_.queueMessage(std::format("{} RequestDefaultAgent", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to RequestDefaultAgent", printPrefix_));
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy_->setProperty("Powered").onInterface(bluezAdapterInterfaceName_).toValue(true);
		messageQueue_.queueMessage(std::format("{} bluetooth power on", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth power on", printPrefix_));
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy_->setProperty("Alias").onInterface(bluezAdapterInterfaceName_).toValue(bluezProfile_->getName());
		messageQueue_.queueMessage(std::format("{} bluetooth alias \"{}\"", printPrefix_, bluezProfile_->getName()));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth alias \"{}\"", printPrefix_, bluezProfile_->getName()));
		printSdbusError(error);
	}

	try
	{
		bluezProfileManagerProxy_->callMethod("RegisterProfile")
			.onInterface(bluezProfileManagerInterfaceName_)
			//.withArguments(bluezProfile->getObjectPath(), bluezProfile->getRandomUUID(), bluezProfile->getOptions());
			.withArguments(bluezProfile_->getObjectPath(), bluezProfile_->getControllerUUID(), bluezProfile_->getOptions());
		messageQueue_.queueMessage(std::format("{} RegisterProfile", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to RegisterProfile", printPrefix_));
		printSdbusError(error);
	}

	try
	{
		std::vector<std::string> advertisedSdpRecordUUIDs = bluezAdapterProxy_->getProperty("UUIDs")
			.onInterface(bluezAdapterInterfaceName_)
			.get<std::vector<std::string>>();
		messageQueue_.queueMessage(std::format("{} advertised SDP Record UUIDs:", printPrefix_));
		for(size_t x = 0; x < advertisedSdpRecordUUIDs.size(); ++x)
		{
			messageQueue_.queueMessage(std::format("{} {}", printPrefix_, advertisedSdpRecordUUIDs.at(x)));
		}
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to get sdpRecordUUIDs", printPrefix_));
		printSdbusError(error);
	}

	std::this_thread::sleep_for(std::chrono::milliseconds(200)); //hack. Wait, otherwise other dbus calls reset device class for some reason
	if(setBluetoothClassOfDeviceToGamepadJoystick())
	{
		messageQueue_.queueMessage(std::format("[joyconSpoofer] bluetooth device class change to Gamepad/Joystick"));
	} else
	{
		messageQueue_.queueMessage(std::format("[joyconSpoofer] failed to bluetooth device class change to Gamepad/Joystick"));
	}
}

BluezDbus::~BluezDbus()
{
	try
	{
		bluezProfileManagerProxy_->callMethod("UnregisterProfile")
			.onInterface(bluezProfileManagerInterfaceName_)
			.withArguments(bluezProfile_->getObjectPath());
		messageQueue_.queueMessage(std::format("{} UnregisterProfile", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to UnregisterProfile", printPrefix_));
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy_->callMethod("UnregisterAgent")
			.onInterface(bluezAgentManagerInterfaceName_)
			.withArguments(bluezAgent_->getObjectPath());
		messageQueue_.queueMessage(std::format("{} UnregisterAgent", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to UnregisterAgent", printPrefix_));
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy_->setProperty("Alias").onInterface(bluezAdapterInterfaceName_).toValue("");
		messageQueue_.queueMessage(std::format("{} bluetooth alias reset", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth alias reset", printPrefix_));
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy_->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName_).toValue(false);
		messageQueue_.queueMessage(std::format("{} bluetooth discoverable off", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth discoverable off", printPrefix_));
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy_->setProperty("Pairable").onInterface(bluezAdapterInterfaceName_).toValue(false);
		messageQueue_.queueMessage(std::format("{} bluetooth pairable off", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth pairable off", printPrefix_));
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy_->setProperty("Powered").onInterface(bluezAdapterInterfaceName_).toValue(false);
		messageQueue_.queueMessage(std::format("{} bluetooth power off", printPrefix_));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth power off", printPrefix_));
		printSdbusError(error);
	}

	systemBusConnection_->leaveEventLoop();
	messageQueue_.queueMessage(std::format("{} BluezDbus Destroyed!", printPrefix_));
}

bool BluezDbus::setDiscoverable(bool on)
{
	try
	{
		bluezAdapterProxy_->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName_).toValue(on);
		messageQueue_.queueMessage(std::format("{} bluetooth discoverable {}", printPrefix_, on ? "on" : "off"));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth discoverable {}", printPrefix_, on ? "on" : "off"));
		printSdbusError(error);
		return false;
	}
	return true;
}

bool BluezDbus::setPairable(bool on)
{
	try
	{
		bluezAdapterProxy_->setProperty("Pairable").onInterface(bluezAdapterInterfaceName_).toValue(on);
		messageQueue_.queueMessage(std::format("{} bluetooth pairable {}", printPrefix_, on ? "on" : "off"));
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth pairable off {}", printPrefix_, on ? "on" : "off"));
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
		if(it->second.count(bluezDeviceInterfaceName_))
		{
			try
			{
				bluezAdapterProxy_->callMethod("RemoveDevice")
					.onInterface(bluezAdapterInterfaceName_)
					.withArguments(it->first);
				messageQueue_.queueMessage(std::format("{} removed device {}", printPrefix_, it->first.c_str()));
			} catch(sdbus::Error& error)
			{
				messageQueue_.queueMessage(std::format("{} failed to remove device {}", printPrefix_, it->first.c_str()));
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
		if(it->second.count(bluezDeviceInterfaceName_))
		{
			std::unique_ptr<sdbus::IProxy> deviceProxy = sdbus::createProxy(*systemBusConnection_, bluezGenericServiceName_, it->first);
			try
			{
				connectedDeviceMac = deviceProxy->getProperty("Address").onInterface(bluezDeviceInterfaceName_).get<std::string>();
			} catch(sdbus::Error& error)
			{
				messageQueue_.queueMessage(std::format("{} failed to get device Address", printPrefix_));
				printSdbusError(error);
			}
			try
			{
				deviceProxy->setProperty("Trusted").onInterface(bluezDeviceInterfaceName_).toValue(true);
			} catch(sdbus::Error& error)
			{
				messageQueue_.queueMessage(std::format("{} failed to trust device {}", printPrefix_, connectedDeviceMac));
				printSdbusError(error);
			}
			break;
		}
	}

	std::fstream write;
	write.open(pairedSavedSwitchMacFilePath_, std::fstream::out | std::fstream::trunc);
	if(write.fail())
	{
		messageQueue_.queueMessage(std::format("{} failed to write to \"{}\"", printPrefix_, pairedSavedSwitchMacFilePath_));
	} else
	{
		write << connectedDeviceMac;
	}

	return connectedDeviceMac;
}

std::string BluezDbus::getSavedPairedSwitchMacFilePath()
{
	return pairedSavedSwitchMacFilePath_;
}

bool BluezDbus::setBluetoothClassOfDeviceToGamepadJoystick()
{
	const int gamepadJoystickBluetoothClass = 0x002508; //joycons???
	//const int gamepadJoystickBluetoothClass = 0x002504; //pro-controller???

	int deviceId = hci_get_route(NULL);
	int deviceSocket = hci_open_dev(deviceId);
	if(deviceId < 0 || deviceSocket < 0)
	{
		messageQueue_.queueMessage(std::format("failed to open HCI device to set classOfDevice"));
		return false;
	}

	if(hci_write_class_of_dev(deviceSocket, gamepadJoystickBluetoothClass, 1000) < 0)
	{
		messageQueue_.queueMessage(std::format("failed to set HCI device to device class {}", gamepadJoystickBluetoothClass));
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
		freedesktopObjectManagerProxy_->callMethod("GetManagedObjects")
			.onInterface(freedesktopObjectManagerInterfaceName_)
			.storeResultsTo(managedObjects);
	} catch(sdbus::Error& error)
	{
		messageQueue_.queueMessage(std::format("{} failed to GetManagedObjects", printPrefix_));
		printSdbusError(error);
		return false;
	}
	return true;
}

void BluezDbus::printSdbusError(sdbus::Error& error)
{
	messageQueue_.queueMessage
	(
		std::format
		(
			"{} ERROR\nmessage: {}\nname: {}\nisValid: {}\nwhat: {}", printPrefix_,
			error.getMessage(),
			error.getName(),
			error.isValid(),
			error.what()
		)
	);
}
