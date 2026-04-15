#ifndef BLUEZPROFILE_HPP
#define BLUEZPROFILE_HPP

#include "MessageQueue.hpp"
#include <sdbus-c++/sdbus-c++.h>

class BluezProfile
{
public:
	BluezProfile(sdbus::IConnection& systemBusConnection, std::string registerProfileName);
	~BluezProfile();

	sdbus::InterfaceName getInferfaceName();
	sdbus::ObjectPath getObjectPath();
	std::map<std::string, sdbus::Variant> getOptions();
	std::string getName();
	std::string getServiceRecord();
	std::string getRandomUUID();
	std::string getControllerUUID();

private:
	const std::string printPrefix = "[BluezProfile]";
	const std::string HIDServiceUUID = "00001000-0000-1000-8000-00805f9b34fb";
	MessageQueue& messageQueue = MessageQueue::getInstance();

	std::string name;
	std::unique_ptr<sdbus::IObject> bluezProfile;
	sdbus::InterfaceName bluezProfileInterfaceName{"org.bluez.Profile1"};
	sdbus::ObjectPath bluezProfileObjectPath{"/org/bluez/joyconSpooferProfile"};
	std::map<std::string, sdbus::Variant> options =
	{
		{ "Name", sdbus::Variant{name} },
		{ "Service", sdbus::Variant{HIDServiceUUID} },
		{ "Role", sdbus::Variant{"server"} },
		{ "RequireAuthentication", sdbus::Variant{false} },
		{ "RequireAuthorization", sdbus::Variant{false} },
		{ "AutoConnect", sdbus::Variant{false} },
		{ "ServiceRecord", sdbus::Variant{getServiceRecord()} },
	};
};

#endif //BLUEZPROFILE_HPP
