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
	const std::string printPrefix = "[BluezDbus]";
	const std::string pairedSavedSwitchMacFilePath = "resources/pairedSwitchMac.txt";
	MessageQueue& messageQueue = MessageQueue::getInstance();

	bool getManagedObjects(ManagedObjects& managedObjects);
	void printSdbusError(sdbus::Error& error);

	std::unique_ptr<sdbus::IConnection> systemBusConnection;

	sdbus::ServiceName bluezGenericServiceName{"org.bluez"};

	sdbus::InterfaceName bluezAdapterInterfaceName{"org.bluez.Adapter1"};
	sdbus::ObjectPath bluezAdapterObjectPath{"/org/bluez/hci0"};
	std::unique_ptr<sdbus::IProxy> bluezAdapterProxy;

	std::unique_ptr<BluezAgent> bluezAgent;
	sdbus::InterfaceName bluezAgentManagerInterfaceName{"org.bluez.AgentManager1"};
	sdbus::ObjectPath bluezAgentManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezAgentManagerProxy;

	std::unique_ptr<BluezProfile> bluezProfile;
	sdbus::InterfaceName bluezProfileInterfaceName{"org.bluez.Profile1"};
	sdbus::InterfaceName bluezProfileManagerInterfaceName{"org.bluez.ProfileManager1"};
	sdbus::ObjectPath bluezProfileManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezProfileManagerProxy;

	sdbus::InterfaceName bluezDeviceInterfaceName{"org.bluez.Device1"};
	sdbus::InterfaceName freedesktopObjectManagerInterfaceName{"org.freedesktop.DBus.ObjectManager"};
	sdbus::ObjectPath freedesktopObjectManagerObjectPath{"/"};
	std::unique_ptr<sdbus::IProxy> freedesktopObjectManagerProxy;
};

#endif //BLUEZDBUS_HPP
