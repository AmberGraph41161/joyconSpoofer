#include <chrono>
#include <iostream>
#include <memory>
#include <print>
#include <cstdlib>
#include <signal.h>

#include <thread>
#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include <sdbus-c++/sdbus-c++.h>

#include "Controller.hpp"

static bool sigintTwice = false;
void signalHandle(int sig)
{
	if(sigintTwice)
	{
		exit(EXIT_FAILURE);
	} else
	{
		std::println("press ctrl-c one more time to exit");
		sigintTwice = true;
	}
}

int main()
{
	const std::string printPrefix = "[joyconspoofer]";
	if(geteuid() != 0)
	{
		std::println(stderr, "{} must be run as root!", printPrefix);
		exit(EXIT_FAILURE);
	}
	signal(SIGINT, signalHandle);

	std::unique_ptr<Controller> controllerUniquePtr;// = std::make_unique<Controller>(ControllerType::ProController);
	std::string getlineString;

	std::println("{} choose controller type:", printPrefix);
	std::println("1. ProController");
	std::println("2. LeftJoycon");
	std::println("3. RightJoycon");
	std::getline(std::cin, getlineString);
	for(size_t x = 0; x < getlineString.size(); ++x)
	{
		getlineString.at(x) = std::tolower(getlineString.at(x));
	}

	if(getlineString.find("1") != std::string::npos || getlineString.find("pro") != std::string::npos)
	{
		std::println("{} creating ProController...", printPrefix);
		controllerUniquePtr = std::make_unique<Controller>(ControllerType::ProController);
	} else if(getlineString.find("2") != std::string::npos || getlineString.find("left") != std::string::npos)
	{
		std::println("{} creating LeftJoycon...", printPrefix);
		controllerUniquePtr = std::make_unique<Controller>(ControllerType::LeftJoycon);
	} else if(getlineString.find("3") != std::string::npos || getlineString.find("right") != std::string::npos)
	{
		std::println("{} creating RightJoycon...", printPrefix);
		controllerUniquePtr = std::make_unique<Controller>(ControllerType::RightJoycon);
	} else
	{
		std::println("{} creating default ProController...", printPrefix);
		controllerUniquePtr = std::make_unique<Controller>(ControllerType::ProController);
	}

	while(true)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	std::println("{} done.", printPrefix);
	return 0;
}
