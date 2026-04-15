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
	std::string front = messages.front();
	messages.pop();
	return std::optional<std::string>(front);
}
