#include "MessageQueue.hpp"
#include <mutex>

MessageQueue& MessageQueue::getInstance()
{
	static MessageQueue messageQueue;
	return messageQueue;
}

void MessageQueue::queueMessage(std::string message)
{
	std::lock_guard<std::mutex> lockGuard(messagesQueueMutex_);
	messages_.push(message);
}

std::optional<std::string> MessageQueue::getNextMessage()
{
	std::lock_guard<std::mutex> lockGuard(messagesQueueMutex_);
	if(messages_.empty())
	{
		return std::nullopt;
	}

	if(messages_.size() > globMessageThreshold_)
	{
		std::string globbedMessage = messages_.front() + '\n';
		messages_.pop();
		while(!messages_.empty())
		{
			globbedMessage += messages_.front();
			messages_.pop();
			if(!messages_.empty())
			{
				globbedMessage += '\n';
			}
		}
		return globbedMessage;
	}

	std::string front = messages_.front();
	messages_.pop();
	return std::optional<std::string>(front);
}

extern "C" void queueMessage(const char* message)
{
	MessageQueue& messageQueue = MessageQueue::getInstance();
	messageQueue.queueMessage(message);
}
