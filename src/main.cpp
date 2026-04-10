#include <iostream>
#include <memory>
#include <print>
#include <cstdlib>
#include <signal.h>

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

	std::unique_ptr<Controller> controllerUniquePtr = std::make_unique<Controller>(ControllerType::ProController);

	std::string getlineString;
	std::println("type \"quit\" or \"exit\" to safely exit program");
	std::print("{} > ", printPrefix);
	while(std::getline(std::cin, getlineString))
	{
		sigintTwice = false;
		if(getlineString.find("help") != std::string::npos)
		{
			std::println("type \"quit\" or \"exit\" to safely exit program");
			std::println("type \"status\" to check spoofed controller status");
			std::println("type \"connect\" to start connecting");
			std::println("type \"pair\" to start pairing");
			std::println("type \"pro\" to start swap to pro-controller");
			std::println("type \"left\" to start swap to left-joycon");
			std::println("type \"right\" to start swap to right-joycon");
		} else if
		(
			getlineString.find("quit") != std::string::npos ||
			getlineString.find("exit") != std::string::npos
		)
		{
			std::println("{} exiting...", printPrefix);
			controllerUniquePtr->stopLoops();
			break;
		} else if(getlineString.find("status") != std::string::npos)
		{
			std::println("{} Controller connecting: {}", printPrefix, controllerUniquePtr->isConnecting());
			std::println("{} Controller connected: {}", printPrefix, controllerUniquePtr->isConnected());
			std::println("{} Controller pairing: {}", printPrefix, controllerUniquePtr->isPairing());
			std::println("{} Controller paired: {}", printPrefix, controllerUniquePtr->isPaired());
		} else if(getlineString.find("connect") != std::string::npos)
		{
			controllerUniquePtr->startConnecting();
		} else if(getlineString.find("pair") != std::string::npos)
		{
			controllerUniquePtr->startPairing();
		} else if(getlineString.find("ploop") != std::string::npos)
		{
			controllerUniquePtr->togglePairLoop();
		} else if(getlineString.find("pro") != std::string::npos)
		{
			controllerUniquePtr.reset();
			controllerUniquePtr = std::make_unique<Controller>(ControllerType::ProController);
			std::println("swapped to ProController");
		} else if(getlineString.find("left") != std::string::npos)
		{
			controllerUniquePtr.reset();
			controllerUniquePtr = std::make_unique<Controller>(ControllerType::LeftJoycon);
			std::println("swapped to LeftJoycon");
		} else if(getlineString.find("right") != std::string::npos)
		{
			controllerUniquePtr.reset();
			controllerUniquePtr = std::make_unique<Controller>(ControllerType::RightJoycon);
			std::println("swapped to RightJoycon");
		}   else
		{
			std::println("uknown command");
		}
		std::print("{} > ", printPrefix);
	}

	std::println("{} done.", printPrefix);
	return 0;
}
