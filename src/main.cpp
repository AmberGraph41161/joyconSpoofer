#include <iostream>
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

	Controller controller(ControllerType::ProController);
	//Controller controller(ControllerType::LeftJoycon);
	//Controller controller(ControllerType::RightJoycon);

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
			std::println("type \"ploop\" to start toggle pairing loop on L2Cap receive EOF");
		} else if
		(
			getlineString.find("quit") != std::string::npos ||
			getlineString.find("exit") != std::string::npos
		)
		{
			std::println("{} exiting...", printPrefix);
			controller.stopLoops();
			break;
		} else if(getlineString.find("status") != std::string::npos)
		{
			std::println("{} Controller connecting: {}", printPrefix, controller.isConnecting());
			std::println("{} Controller connected: {}", printPrefix, controller.isConnected());
			std::println("{} Controller pairing: {}", printPrefix, controller.isPairing());
			std::println("{} Controller paired: {}", printPrefix, controller.isPaired());
		} else if(getlineString.find("connect") != std::string::npos)
		{
			controller.startConnecting();
		} else if(getlineString.find("pair") != std::string::npos)
		{
			controller.startPairing();
		} else if(getlineString.find("ploop") != std::string::npos)
		{
			controller.togglePairLoop();
		} else
		{
			std::println("uknown command");
		}
		std::print("{} > ", printPrefix);
	}

	std::println("{} done.", printPrefix);
	return 0;
}
