#ifndef BLUEZDBUS_HPP
#define BLUEZDBUS_HPP

#include <memory>
#include <sdbus-c++/sdbus-c++.h>

#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include "BluezAgent.hpp"
#include "BluezProfile.hpp"

class BluezDbus
{
public:
	BluezDbus();
	~BluezDbus();
	bool setDiscoverable(bool on);
	bool setPairable(bool on);
	bool setBluetoothClassOfDeviceToGamepadJoystick();
	std::string getTrustAndSaveConnectedDeviceMac();

private:
	const std::string printPrefix = "[BluezDbus]";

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
	sdbus::InterfaceName bluezProfileManagerInterfaceName{"org.bluez.ProfileManager1"};
	sdbus::ObjectPath bluezProfileManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezProfileManagerProxy;

	sdbus::InterfaceName bluezDeviceInterfaceName{"org.bluez.Device1"};
	sdbus::InterfaceName freedesktopObjectManagerInterfaceName{"org.freedesktop.DBus.ObjectManager"};
	sdbus::ObjectPath freedesktopObjectManagerObjectPath{"/"};
	std::unique_ptr<sdbus::IProxy> freedesktopObjectManagerProxy;

	std::string connectedDeviceMac = "";
};

#endif //BLUEZDBUS_HPP
