#include <print>

#include <sdbus-c++/sdbus-c++.h>

int main()
{
	std::unique_ptr<sdbus::IConnection> systemBusConnection = sdbus::createSystemBusConnection();
	sdbus::ServiceName bluezServiceName{"org.bluez"};
	sdbus::InterfaceName bluezAdapterInterfaceName{"org.bluez.Adapter1"};
	sdbus::ObjectPath bluezAdapterObjectPath{"/org/bluez/hci0"};
	std::unique_ptr<sdbus::IProxy> bluezAdapterProxy = sdbus::createProxy(*systemBusConnection, bluezServiceName, bluezAdapterObjectPath);

	bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(true);
	std::println("bluetooth power on!");
	std::println("sleeping 3 seconds...");
	std::this_thread::sleep_for(std::chrono::seconds(3));
	bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(false);
	std::println("bluetooth power off!");

	return 0;
}
