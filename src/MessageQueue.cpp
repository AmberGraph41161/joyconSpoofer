#include "MessageQueue.hpp"
#include <mutex>

MessageQueue& MessageQueue::getInstance()
{
	static MessageQueue messageQueue;
	return messageQueue;
}

void MessageQueue::queueMessage(std::string message)
{
	std::lock_guard<std::mutex> lockGuard(messagesQueueMutex);
	messages.push(message);
}

std::optional<std::string> MessageQueue::getNextMessage()
{
	std::lock_guard<std::mutex> lockGuard(messagesQueueMutex);
	if(messages.empty())
	{
		return std::nullopt;
	}

	if(messages.size() > globMessageThreshold)
	{
		std::string globbedMessage = messages.front() + '\n';
		messages.pop();
		while(!messages.empty())
		{
			globbedMessage += messages.front();
			messages.pop();
			if(!messages.empty())
			{
				globbedMessage += '\n';
			}
		}
		return globbedMessage;
	}

	std::string front = messages.front();
	messages.pop();
	return std::optional<std::string>(front);
}

extern "C" void queueMessage(const char* message)
{
	MessageQueue& messageQueue = MessageQueue::getInstance();
	messageQueue.queueMessage(message);
}
