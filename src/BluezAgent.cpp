#include "BluezAgent.hpp"

#include <random>
#include <print>
#include <sdbus-c++/sdbus-c++.h>

BluezAgent::BluezAgent(sdbus::IConnection& systemBusConnection)
{
	bluezAgent = sdbus::createObject(systemBusConnection, bluezAgentObjectPath);
	bluezAgent->addVTable
	(
		sdbus::registerMethod("Release").implementedAs
		(
			[]()
			{
				std::println("BluezAgent Released called");
			}
		),
		sdbus::registerMethod("RequestPinCode").withInputParamNames("device").withOutputParamNames("pincode").implementedAs
		(
			[](sdbus::ObjectPath device)
			{
				std::random_device randomDevice;
				std::mt19937 mt(randomDevice());
				std::uniform_int_distribution<int> oneTwoThree(1, 3);
				std::uniform_int_distribution<char> lowerChars('a', 'z');
				std::uniform_int_distribution<char> upperChars('A', 'Z');
				std::uniform_int_distribution<char> ints('0', '9');

				std::string returnString = "";
				for(int x = 0; x < 16; ++x)
				{
					switch(oneTwoThree(mt))
					{
						case 1:
							returnString += lowerChars(mt);
						break;
						case 2:
							returnString += upperChars(mt);
						break;
						case 3:
							returnString += ints(mt);
						break;
					}
				}

				std::println("RequestPincCode: {}", returnString);
				return returnString;
			}
		),
		sdbus::registerMethod("DisplayPinCode").withInputParamNames("device", "pincode").implementedAs
		(
			[](sdbus::ObjectPath device, std::string pincode)
			{
				std::println("DisplayPinCode: {}", pincode);
			}
		),
		sdbus::registerMethod("RequestPasskey").withInputParamNames("device").withOutputParamNames("passkey").implementedAs
		(
			[](sdbus::ObjectPath device)
			{
				std::random_device randomDevice;
				std::mt19937 mt(randomDevice());
				std::uniform_int_distribution<uint32_t> dist(0, 999999);
				uint32_t ret = dist(mt);
				std::println("RequestPasskey: {:06}", ret);
				return ret;
			}
		),
		sdbus::registerMethod("DisplayPasskey").withInputParamNames("device", "passkey", "entered").implementedAs
		(
			[](sdbus::ObjectPath device, uint32_t passkey, uint16_t entered)
			{
				std::println("DisplayPassKey called");
				std::println("passkey: {:06}", passkey);
				std::println("entered: {:06}", entered);
			}
		),
		sdbus::registerMethod("RequestConfirmation").withInputParamNames("device", "passkey").implementedAs
		(
			[](sdbus::ObjectPath device, uint32_t passkey)
			{
				std::println("RequestConfirmation: {:06}", passkey);
			}
		),
		sdbus::registerMethod("RequestAuthorization").withInputParamNames("device").implementedAs
		(
			[](sdbus::ObjectPath device)
			{
				std::println("RequestAuthorization auto accepting");
			}
		),
		sdbus::registerMethod("AuthorizeService").withInputParamNames("device", "uuid").implementedAs
		(
			[](sdbus::ObjectPath device, std::string uuid)
			{
				std::println("AuthorizeService auto accepting: {}", uuid);
			}
		),
		sdbus::registerMethod("Cancel").implementedAs
		(
			[]()
			{
				std::println("Cancel called");
			}
		)
	).forInterface(bluezAgentInterfaceName);
}


sdbus::ObjectPath BluezAgent::getObjectPath()
{
	return bluezAgentObjectPath;
}

std::string BluezAgent::getCapability()
{
	//return "DisplayOnly";
	//return "DisplayYesNo";
	//return "KeyboardOnly";
	//return "NoInputNoOutput";
	return "KeyboardDisplay";
}

