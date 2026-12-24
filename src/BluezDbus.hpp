#ifndef BLUEZDBUS_HPP
#define BLUEZDBUS_HPP

#include <memory>
#include <sdbus-c++/sdbus-c++.h>

#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include "MessageQueue.hpp"
#include "BluezAgent.hpp"
#include "BluezProfile.hpp"

//as of Monday, March 23, 2026, 12:10:32
//yeah idk either. This is a horrendus data type
//"https://dbus.freedesktop.org/doc/dbus-specification.html#standard-interfaces-objectmanager"
using ManagedObjects =
std::map
<
	sdbus::ObjectPath,
	std::map
	<
		std::string,
		std::map
		<
			std::string,
			sdbus::Variant
		>
	>
>;

class BluezDbus
{
public:
	BluezDbus(std::string registerProfileName);
	~BluezDbus();
	bool setDiscoverable(bool on);
	bool setPairable(bool on);
	bool setBluetoothClassOfDeviceToGamepadJoystick();
	bool removeAllSavedDevices();
	std::string getTrustAndSaveConnectedDeviceMac();
	std::string getSavedPairedSwitchMacFilePath();

private:
	const std::string printPrefix_ = "[BluezDbus]";
	const std::string pairedSavedSwitchMacFilePath_ = "resources/pairedSwitchMac.txt";
	MessageQueue& messageQueue_ = MessageQueue::getInstance();

	bool getManagedObjects(ManagedObjects& managedObjects);
	void printSdbusError(sdbus::Error& error);

	std::unique_ptr<sdbus::IConnection> systemBusConnection_;

	sdbus::ServiceName bluezGenericServiceName_{"org.bluez"};

	sdbus::InterfaceName bluezAdapterInterfaceName_{"org.bluez.Adapter1"};
	sdbus::ObjectPath bluezAdapterObjectPath_{"/org/bluez/hci0"};
	std::unique_ptr<sdbus::IProxy> bluezAdapterProxy_;

	std::unique_ptr<BluezAgent> bluezAgent_;
	sdbus::InterfaceName bluezAgentManagerInterfaceName_{"org.bluez.AgentManager1"};
	sdbus::ObjectPath bluezAgentManagerObjectPath_{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezAgentManagerProxy_;

	std::unique_ptr<BluezProfile> bluezProfile_;
	sdbus::InterfaceName bluezProfileInterfaceName_{"org.bluez.Profile1"};
	sdbus::InterfaceName bluezProfileManagerInterfaceName_{"org.bluez.ProfileManager1"};
	sdbus::ObjectPath bluezProfileManagerObjectPath_{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezProfileManagerProxy_;

	sdbus::InterfaceName bluezDeviceInterfaceName_{"org.bluez.Device1"};
	sdbus::InterfaceName freedesktopObjectManagerInterfaceName_{"org.freedesktop.DBus.ObjectManager"};
	sdbus::ObjectPath freedesktopObjectManagerObjectPath_{"/"};
	std::unique_ptr<sdbus::IProxy> freedesktopObjectManagerProxy_;
};

#endif //BLUEZDBUS_HPP
