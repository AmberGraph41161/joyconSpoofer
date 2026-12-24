#include "BluezAgent.hpp"

#include <random>
#include <sdbus-c++/sdbus-c++.h>

BluezAgent::BluezAgent(sdbus::IConnection& systemBusConnection)
{
	bluezAgent_ = sdbus::createObject(systemBusConnection, bluezAgentObjectPath_);
	bluezAgent_->addVTable
	(
		sdbus::registerMethod("Release").implementedAs
		(
			[this]()
			{
				messageQueue_.queueMessage(std::format("{} BluezAgent Released called", printPrefix_));
			}
		),
		sdbus::registerMethod("RequestPinCode").withInputParamNames("device").withOutputParamNames("pincode").implementedAs
		(
			[this](sdbus::ObjectPath device)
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

				messageQueue_.queueMessage(std::format("{} RequestPincCode: {}", printPrefix_, returnString));
				return returnString;
			}
		),
		sdbus::registerMethod("DisplayPinCode").withInputParamNames("device", "pincode").implementedAs
		(
			[this](sdbus::ObjectPath device, std::string pincode)
			{
				messageQueue_.queueMessage(std::format("{} DisplayPinCode: {}", printPrefix_, pincode));
			}
		),
		sdbus::registerMethod("RequestPasskey").withInputParamNames("device").withOutputParamNames("passkey").implementedAs
		(
			[this](sdbus::ObjectPath device)
			{
				std::random_device randomDevice;
				std::mt19937 mt(randomDevice());
				std::uniform_int_distribution<uint32_t> dist(0, 999999);
				uint32_t ret = dist(mt);
				messageQueue_.queueMessage(std::format("{} RequestPasskey: {:06}", printPrefix_, ret));
				return ret;
			}
		),
		sdbus::registerMethod("DisplayPasskey").withInputParamNames("device", "passkey", "entered").implementedAs
		(
			[this](sdbus::ObjectPath device, uint32_t passkey, uint16_t entered)
			{
				messageQueue_.queueMessage(std::format("{} DisplayPassKey called", printPrefix_));
				messageQueue_.queueMessage(std::format("{} passkey: {:06}", printPrefix_, passkey));
				messageQueue_.queueMessage(std::format("{} entered: {:06}", printPrefix_, entered));
			}
		),
		sdbus::registerMethod("RequestConfirmation").withInputParamNames("device", "passkey").implementedAs
		(
			[this](sdbus::ObjectPath device, uint32_t passkey)
			{
				messageQueue_.queueMessage(std::format("{} RequestConfirmation: {:06}", printPrefix_, passkey));
			}
		),
		sdbus::registerMethod("RequestAuthorization").withInputParamNames("device").implementedAs
		(
			[this](sdbus::ObjectPath device)
			{
				messageQueue_.queueMessage(std::format("{} RequestAuthorization auto accepting", printPrefix_));
			}
		),
		sdbus::registerMethod("AuthorizeService").withInputParamNames("device", "uuid").implementedAs
		(
			[this](sdbus::ObjectPath device, std::string uuid)
			{
				messageQueue_.queueMessage(std::format("{} AuthorizeService auto accepting: {}", printPrefix_, uuid));
			}
		),
		sdbus::registerMethod("Cancel").implementedAs
		(
			[this]()
			{
				messageQueue_.queueMessage(std::format("{} Cancel called", printPrefix_));
			}
		)
	).forInterface(bluezAgentInterfaceName_);
}

BluezAgent::~BluezAgent()
{
	messageQueue_.queueMessage(std::format("{} BluezAgent Destroyed!", printPrefix_));
}

sdbus::ObjectPath BluezAgent::getObjectPath()
{
	return bluezAgentObjectPath_;
}

std::string BluezAgent::getCapability()
{
	//return "DisplayOnly";
	//return "DisplayYesNo";
	//return "KeyboardOnly";
	//return "NoInputNoOutput";
	return "KeyboardDisplay";
}

