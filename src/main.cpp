#include <iostream>
#include <print>
#include <cstdlib>
#include <signal.h>

#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include <sdbus-c++/sdbus-c++.h>

#include "BluezDbus.hpp"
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

	BluezDbus bluezDbus;
	Controller controller(ControllerType::ProController, bluezDbus);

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
			std::print("{} > ", printPrefix);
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
		} else
		{
			std::println("uknown command");
		}
		std::print("{} > ", printPrefix);
	}

	std::println("{} done.", printPrefix);
	return 0;
}
