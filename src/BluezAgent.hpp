#ifndef BLUEZAGENT_HPP
#define BLUEZAGENT_HPP

#include "MessageQueue.hpp"
#include <sdbus-c++/sdbus-c++.h>

class BluezAgent
{
public:
	BluezAgent(sdbus::IConnection& systemBusConnection);
	~BluezAgent();

	sdbus::ObjectPath getObjectPath();
	std::string getCapability();

private:
	const std::string printPrefix_ = "[BluezAgent]";
	MessageQueue& messageQueue_ = MessageQueue::getInstance();

	std::unique_ptr<sdbus::IObject> bluezAgent_;
	sdbus::InterfaceName bluezAgentInterfaceName_{"org.bluez.Agent1"};
	sdbus::ObjectPath bluezAgentObjectPath_{"/org/bluez/joyconSpooferAgent"};
};

#endif //BLUEZAGENT_HPP
