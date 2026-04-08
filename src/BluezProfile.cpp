#include "BluezProfile.hpp"

#include <fstream>
#include <filesystem>
#include <random>
#include <print>
#include <sdbus-c++/sdbus-c++.h>

BluezProfile::BluezProfile(sdbus::IConnection& systemBusConnection, std::string registerProfileName)
	: name(registerProfileName)
{

	bluezProfile = sdbus::createObject(systemBusConnection, bluezProfileObjectPath);
	bluezProfile->addVTable
	(
		sdbus::registerMethod("Release").implementedAs
		(
			[]()
			{
				std::println("BluezProfile Release called");
			}
		),
		sdbus::registerMethod("NewConnection").withInputParamNames("device", "fd", "fd_properties").implementedAs
		(
			[](sdbus::ObjectPath object, sdbus::UnixFd fd, std::map<std::string, sdbus::Variant> fd_properties)
			{
				std::println("NewConnection");
				std::println("fd: {}", fd.get());
				std::println("properties:");
				for
				(
					std::map<std::string, sdbus::Variant>::iterator it = fd_properties.begin();
					it != fd_properties.end();
					++it
				)
				{
					std::print("Key: {}, Value: ", it->first);
					if(strcmp(it->second.peekValueType(), "s") == 0)
					{
						std::print("{}", it->second.get<std::string>());
					} else if(strcmp(it->second.peekValueType(), "i") == 0)
					{
						std::print("{}", it->second.get<int32_t>());
					} else if(strcmp(it->second.peekValueType(), "u") == 0)
					{
						std::print("{}", it->second.get<uint32_t>());
					} else if(strcmp(it->second.peekValueType(), "b") == 0)
					{
						std::print("{}", it->second.get<bool>());
					} else if(strcmp(it->second.peekValueType(), "d") == 0)
					{
						std::print("{}", it->second.get<double>());
					} else if(strcmp(it->second.peekValueType(), "t") == 0)
					{
						std::print("{}", it->second.get<uint64_t>());
					} else if(strcmp(it->second.peekValueType(), "o") == 0)
					{
						std::print("{}", it->second.get<sdbus::ObjectPath>());
					}
					std::print("\n");
				}
			}
		)
	).forInterface(bluezProfileInterfaceName);
}

sdbus::InterfaceName BluezProfile::getInferfaceName()
{
	return bluezProfileInterfaceName;
}

sdbus::ObjectPath BluezProfile::getObjectPath()
{
	return bluezProfileObjectPath;
}

std::map<std::string, sdbus::Variant> BluezProfile::getOptions()
{
	return options;
}

std::string BluezProfile::getName()
{
	return name;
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
			std::println(stderr, "failed to read/find {}", serviceRecordPath.string());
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

	std::println("randomly generated bluetooth profile UUID: {}", returnString);
	return returnString;
}

std::string BluezProfile::getControllerUUID()
{
	return HIDServiceUUID;
}
