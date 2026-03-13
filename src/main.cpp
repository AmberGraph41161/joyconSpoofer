#include <iostream>
#include <memory>
#include <print>

#include <sdbus-c++/sdbus-c++.h>

void printSdbusError(sdbus::Error& error)
{
	std::println(stderr, "ERROR");
	std::print(stderr, "message: {}", error.getMessage()); //.getMessage() appends newline
	std::println(stderr, "name: {}", error.getName());
	std::println(stderr, "isValid: {}", error.isValid());
	std::println(stderr, "what: {}", error.what());
}

int main()
{
	std::unique_ptr<sdbus::IConnection> systemBusConnection = sdbus::createSystemBusConnection();

	sdbus::ServiceName bluezGenericServiceName{"org.bluez"};

	sdbus::InterfaceName bluezAdapterInterfaceName{"org.bluez.Adapter1"};
	sdbus::ObjectPath bluezAdapterObjectPath{"/org/bluez/hci0"};
	std::unique_ptr<sdbus::IProxy> bluezAdapterProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezAdapterObjectPath);

	sdbus::InterfaceName bluezProfileManagerInterfaceName{"org.bluez.ProfileManager1"};
	sdbus::ObjectPath bluezProfileManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezProfileManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezProfileManagerObjectPath);

	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("bluetooth power on");
	} catch(sdbus::Error& error)
	{
		std::println("failed to bluetooth power on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("bluetooth discoverable on");
	} catch(sdbus::Error& error)
	{
		std::println("failed to bluetooth discoverable on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("bluetooth pariable on");
	} catch(sdbus::Error& error)
	{
		std::println("failed to bluetooth pariable on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue("spoofer");
		std::println("bluetooth alias \"{}\"", "spoofer");
	} catch(sdbus::Error& error)
	{
		std::println("failed to bluetooth alias \"spoofer\"");
		printSdbusError(error);
	}

	std::println("cin.get(), cleanup afterwards");
	std::cin.get();

	bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue("");
	std::println("bluetooth alias reset");
	bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(false);
	std::println("bluetooth discoverable off");
	bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(false);
	std::println("bluetooth pairable off");
	bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(false);
	std::println("bluetooth power off");
	std::println("done.");
	return 0;
}
