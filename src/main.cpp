#include <iostream>
#include <map>
#include <memory>
#include <print>
#include <fstream>
#include <random>
#include <filesystem>
#include <cstdlib>
#include <thread>
#include <signal.h>

#include <unistd.h>

#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include <sdbus-c++/sdbus-c++.h>

class BluezProfile
{
public:
	BluezProfile(sdbus::IConnection& systemBusConnection)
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

	sdbus::InterfaceName getInferfaceName()
	{
		return bluezProfileInterfaceName;
	}

	sdbus::ObjectPath getObjectPath()
	{
		return bluezProfileObjectPath;
	}

	std::map<std::string, sdbus::Variant> getOptions()
	{
		return options;
	}

	std::string getName()
	{
		return name;
	}

	std::string getServiceRecord()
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

	std::string getRandomUUID()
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

private:
	std::string name = "Joy-Con (L)"; //{ "Joy-Con (L)", 0x01 }, { "Joy-Con (R)", 0x02 }, { "Pro Controller", 0x03 }
	std::unique_ptr<sdbus::IObject> bluezProfile;
	sdbus::InterfaceName bluezProfileInterfaceName{"org.bluez.Profile1"};
	sdbus::ObjectPath bluezProfileObjectPath{"/org/bluez/joyconSpooferProfile"};
	std::map<std::string, sdbus::Variant> options =
	{
		{ "Name", sdbus::Variant{name} },
		{ "Service", sdbus::Variant{"00001124-0000-1000-8000-00805f9b34fb"} },
		{ "Role", sdbus::Variant{"server"} },
		//{ "Channel", sdbus::Variant{uint16_t{0}} },
		//{ "PSM", sdbus::Variant{uint16_t{0}} },
		{ "RequireAuthentication", sdbus::Variant{false} },
		{ "RequireAuthorization", sdbus::Variant{false} },
		//{ "AutoConnect", sdbus::Variant{false} },
		{ "ServiceRecord", sdbus::Variant{getServiceRecord()} },
		//{ "Version", sdbus::Variant{uint16_t{0}} },
		//{ "Features", sdbus::Variant{uint16_t{0}} },
	};
};

class BluezAgent
{
public:
	BluezAgent(sdbus::IConnection& systemBusConnection)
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

	sdbus::ObjectPath getObjectPath()
	{
		return bluezAgentObjectPath;
	}

	std::string getCapability()
	{
		//return "DisplayOnly";
		//return "DisplayYesNo";
		//return "KeyboardOnly";
		//return "NoInputNoOutput";
		return "KeyboardDisplay";
	}

private:
	std::unique_ptr<sdbus::IObject> bluezAgent;
	sdbus::InterfaceName bluezAgentInterfaceName{"org.bluez.Agent1"};
	sdbus::ObjectPath bluezAgentObjectPath{"/org/bluez/joyconSpooferAgent"};
};

bool setBluetoothClassOfDevice(uint32_t classOfDevice)
{
	int deviceId = hci_get_route(NULL);
	int deviceSocket = hci_open_dev(deviceId);
	if(deviceId < 0 || deviceSocket < 0)
	{
		std::println(stderr, "failed to open HCI device to set classOfDevice");
		return false;
	}

	if(hci_write_class_of_dev(deviceSocket, classOfDevice, 1000) < 0)
	{
		std::println(stderr, "failed to set HCI device to device class {}", classOfDevice);
		close(deviceSocket);
		return false;
	}

	close(deviceSocket);
	return true;
}

void printSdbusError(sdbus::Error& error)
{
	std::println(stderr, "ERROR");
	std::print(stderr, "message: {}", error.getMessage()); //.getMessage() appends newline
	std::println(stderr, "name: {}", error.getName());
	std::println(stderr, "isValid: {}", error.isValid());
	std::println(stderr, "what: {}", error.what());
}

void signalHandle(int sig)
{
	std::println("type \"quit\" or \"exit\" to exit gracefully!");
}

int main()
{
	if(geteuid() != 0)
	{
		std::println(stderr, "[joyconSpoofer] must be run as root!");
		exit(EXIT_FAILURE);
	}

	signal(SIGINT, signalHandle);

	std::unique_ptr<sdbus::IConnection> systemBusConnection = sdbus::createSystemBusConnection();

	sdbus::ServiceName bluezGenericServiceName{"org.bluez"};

	sdbus::InterfaceName bluezAdapterInterfaceName{"org.bluez.Adapter1"};
	sdbus::ObjectPath bluezAdapterObjectPath{"/org/bluez/hci0"};
	std::unique_ptr<sdbus::IProxy> bluezAdapterProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezAdapterObjectPath);

	sdbus::InterfaceName bluezAgentManagerInterfaceName{"org.bluez.AgentManager1"};
	sdbus::ObjectPath bluezAgentManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezAgentManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezAgentManagerObjectPath);

	BluezAgent bluezAgent(*systemBusConnection);

	sdbus::InterfaceName bluezProfileManagerInterfaceName{"org.bluez.ProfileManager1"};
	sdbus::ObjectPath bluezProfileManagerObjectPath{"/org/bluez"};
	std::unique_ptr<sdbus::IProxy> bluezProfileManagerProxy = sdbus::createProxy(*systemBusConnection, bluezGenericServiceName, bluezProfileManagerObjectPath);

	BluezProfile bluezProfile(*systemBusConnection);

	try
	{
		bluezAgentManagerProxy->callMethod("RegisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath(), bluezAgent.getCapability());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("RequestDefaultAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[joyconSpoofer] bluetooth power on");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth power on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[joyconSpoofer] bluetooth discoverable on");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth discoverable on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(true);
		std::println("[joyconSpoofer] bluetooth pariable on");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth pariable on");
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue(bluezProfile.getName());
		std::println("[joyconSpoofer] bluetooth alias \"{}\"", bluezProfile.getName());
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth alias \"{}\"", bluezProfile.getName());
		printSdbusError(error);
	}

	try
	{
		bluezProfileManagerProxy->callMethod("RegisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			.withArguments(bluezProfile.getObjectPath(), bluezProfile.getRandomUUID(), bluezProfile.getOptions());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	//"https://github.com/mart1nro/joycontrol/issues/8"
	std::this_thread::sleep_for(std::chrono::seconds(1)); //hack. Wait, otherwise other dbus class reset device class
	if(setBluetoothClassOfDevice(0x002508))
	{
		std::println("[joyconSpoofer] bluetooth device class change to Gamepad/Joystick");
	} else
	{
		std::println(stderr, "[joyconSpoofer] failed to bluetooth device class change to Gamepad/Joystick");
	}

	systemBusConnection->enterEventLoopAsync();
	std::string getlineString;
	std::println("type \"quit\" or \"exit\" to safely exit program");
	std::print("[joyconSpoofer] > ");
	while(std::getline(std::cin, getlineString))
	{
		if
		(
			getlineString.find("quit") != std::string::npos ||
			getlineString.find("exit") != std::string::npos
		)
		{
			std::println("[joyconSpoofer] exiting...");
			systemBusConnection->leaveEventLoop();
			break;
		} else if(getlineString.find("help") != std::string::npos)
		{
			std::println();
			std::println("type \"quit\" or \"exit\" to safely exit program");
			std::print("[joyconSpoofer] > ");
		} else
		{
			std::println("uknown command");
		}
		std::print("[joyconSpoofer] > ");
	}

	try
	{
		bluezProfileManagerProxy->callMethod("UnregisterProfile")
			.onInterface(bluezProfileManagerInterfaceName)
			.withArguments(bluezProfile.getObjectPath());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAgentManagerProxy->callMethod("UnregisterAgent")
			.onInterface(bluezAgentManagerInterfaceName)
			.withArguments(bluezAgent.getObjectPath());
	} catch(sdbus::Error& error)
	{
		printSdbusError(error);
	}

	try
	{
		bluezAdapterProxy->setProperty("Alias").onInterface(bluezAdapterInterfaceName).toValue("");
		std::println("[joyconSpoofer] bluetooth alias reset");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth alias reset");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Discoverable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[joyconSpoofer] bluetooth discoverable off");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth discoverable off");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Pairable").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[joyconSpoofer] bluetooth pairable off");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth pairable off");
		printSdbusError(error);
	}
	try
	{
		bluezAdapterProxy->setProperty("Powered").onInterface(bluezAdapterInterfaceName).toValue(false);
		std::println("[joyconSpoofer] bluetooth power off");
	} catch(sdbus::Error& error)
	{
		std::println("[joyconSpoofer] failed to bluetooth power off");
		printSdbusError(error);
	}

	std::println("[joyconSpoofer] done.");
	return 0;
}
