#include "BluezProfile.hpp"

#include <fstream>
#include <filesystem>
#include <random>
#include <sdbus-c++/sdbus-c++.h>

BluezProfile::BluezProfile(sdbus::IConnection& systemBusConnection, std::string registerProfileName)
	: name_(registerProfileName)
{

	bluezProfile_ = sdbus::createObject(systemBusConnection, bluezProfileObjectPath_);
	bluezProfile_->addVTable
	(
		sdbus::registerMethod("Release").implementedAs
		(
			[this]()
			{
				messageQueue_.queueMessage(std::format("{} BluezProfile Release called", printPrefix_));
			}
		),
		sdbus::registerMethod("NewConnection").withInputParamNames("device", "fd", "fd_properties").implementedAs
		(
			[this](sdbus::ObjectPath object, sdbus::UnixFd fd, std::map<std::string, sdbus::Variant> fd_properties)
			{
				messageQueue_.queueMessage(std::format("{} NewConnection", printPrefix_));
				messageQueue_.queueMessage(std::format("fd: {}", fd.get()));
				messageQueue_.queueMessage(std::format("properties:"));
				for
				(
					std::map<std::string, sdbus::Variant>::iterator it = fd_properties.begin();
					it != fd_properties.end();
					++it
				)
				{
					messageQueue_.queueMessage(std::format("Key: {}, Value: ", it->first));
					if(strcmp(it->second.peekValueType(), "s") == 0)
					{
						messageQueue_.queueMessage(std::format("{}", it->second.get<std::string>()));
					} else if(strcmp(it->second.peekValueType(), "i") == 0)
					{
						messageQueue_.queueMessage(std::format("{}", it->second.get<int32_t>()));
					} else if(strcmp(it->second.peekValueType(), "u") == 0)
					{
						messageQueue_.queueMessage(std::format("{}", it->second.get<uint32_t>()));
					} else if(strcmp(it->second.peekValueType(), "b") == 0)
					{
						messageQueue_.queueMessage(std::format("{}", it->second.get<bool>()));
					} else if(strcmp(it->second.peekValueType(), "d") == 0)
					{
						messageQueue_.queueMessage(std::format("{}", it->second.get<double>()));
					} else if(strcmp(it->second.peekValueType(), "t") == 0)
					{
						messageQueue_.queueMessage(std::format("{}", it->second.get<uint64_t>()));
					} else if(strcmp(it->second.peekValueType(), "o") == 0)
					{
						messageQueue_.queueMessage(std::format("{}", it->second.get<sdbus::ObjectPath>()));
					}
					messageQueue_.queueMessage(std::format("\n"));
				}
			}
		)
	).forInterface(bluezProfileInterfaceName_);
}

BluezProfile::~BluezProfile()
{
	messageQueue_.queueMessage(std::format("{} BluezProfile Destroyed!", printPrefix_));
}

sdbus::InterfaceName BluezProfile::getInferfaceName()
{
	return bluezProfileInterfaceName_;
}

sdbus::ObjectPath BluezProfile::getObjectPath()
{
	return bluezProfileObjectPath_;
}

std::map<std::string, sdbus::Variant> BluezProfile::getOptions()
{
	return options_;
}

std::string BluezProfile::getName()
{
	return name_;
}

std::string BluezProfile::getServiceRecord()
{
	const std::filesystem::path serviceRecordPath{"resources/sdp_record_hid_joycons.xml"};
	std::fstream read;
	read.open(serviceRecordPath);
	if(read.fail())
	{
		read.clear();
		read.open(".." / serviceRecordPath);
		if(read.fail())
		{
			messageQueue_.queueMessage(std::format("failed to read/find {}", serviceRecordPath.string()));
			return "";
		}
	}

	std::string returnString = "";
	std::string getlineString;
	while(std::getline(read, getlineString))
	{
		returnString += getlineString;
	}

	return returnString;
}

std::string BluezProfile::getRandomUUID()
{
	std::random_device randomDevice;
	std::mt19937 mt(randomDevice());
	std::uniform_int_distribution<int> oneOrTwo(1, 2);
	std::uniform_int_distribution<char> nums('0', '9');
	std::uniform_int_distribution<char> chars('a', 'z');

	std::string returnString = "";
	for(int x = 0; x < 8; ++x)
	{
		returnString += oneOrTwo(mt) == 1 ? nums(mt) : chars(mt);
	}
	for(int x = 0; x < 3; ++x)
	{
		returnString += '-';
		for(int y = 0; y < 4; ++y)
		{
			returnString += oneOrTwo(mt) == 1 ? nums(mt) : chars(mt);
		}
	}
	returnString += '-';
	for(int x = 0; x < 12; ++x)
	{
		returnString += oneOrTwo(mt) == 1 ? nums(mt) : chars(mt);
	}

	messageQueue_.queueMessage(std::format("randomly generated bluetooth profile UUID: {}", returnString));
	return returnString;
}

std::string BluezProfile::getControllerUUID()
{
	return HIDServiceUUID_;
}
