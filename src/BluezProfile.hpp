#ifndef BLUEZPROFILE_HPP
#define BLUEZPROFILE_HPP

#include <sdbus-c++/sdbus-c++.h>

class BluezProfile
{
public:
	BluezProfile(sdbus::IConnection& systemBusConnection, std::string registerProfileName);

	sdbus::InterfaceName getInferfaceName();
	sdbus::ObjectPath getObjectPath();
	std::map<std::string, sdbus::Variant> getOptions();
	std::string getName();
	std::string getServiceRecord();
	std::string getRandomUUID();
	std::string getControllerUUID();

private:
	const std::string HIDServiceUUID = "00001000-0000-1000-8000-00805f9b34fb";
	//const std::string HIDServiceUUID = "00001124-0000-1000-8000-00805f9b34fb";

	std::string name;
	std::unique_ptr<sdbus::IObject> bluezProfile;
	sdbus::InterfaceName bluezProfileInterfaceName{"org.bluez.Profile1"};
	sdbus::ObjectPath bluezProfileObjectPath{"/org/bluez/joyconSpooferProfile"};
	std::map<std::string, sdbus::Variant> options =
	{
		{ "Name", sdbus::Variant{name} },
		{ "Service", sdbus::Variant{HIDServiceUUID} },
		{ "Role", sdbus::Variant{"server"} },
		//{ "Channel", sdbus::Variant{uint16_t{0}} },
		//{ "PSM", sdbus::Variant{uint16_t{0}} },
		{ "RequireAuthentication", sdbus::Variant{false} },
		{ "RequireAuthorization", sdbus::Variant{false} },
		{ "AutoConnect", sdbus::Variant{false} },
		{ "ServiceRecord", sdbus::Variant{getServiceRecord()} },
		//{ "Version", sdbus::Variant{uint16_t{0}} },
		//{ "Features", sdbus::Variant{uint16_t{0}} },
	};
};

#endif //BLUEZPROFILE_HPP
