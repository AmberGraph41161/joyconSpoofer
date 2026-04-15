#ifndef MESSAGEQUEUE_HPP
#define MESSAGEQUEUE_HPP

#include <mutex>
#include <queue>

class MessageQueue
{
private:
	MessageQueue() = default;
	~MessageQueue() = default;

public:
	MessageQueue(const MessageQueue&) = delete;
	MessageQueue& operator=(const MessageQueue&) = delete;
	static MessageQueue& getInstance();
	void queueMessage(std::string message);
	std::optional<std::string> getNextMessage();

private:
	const size_t globMessageThreshold = 10;
	std::mutex messagesQueueMutex;
	std::queue<std::string> messages;
};

#endif //MESSAGEQUEUE_HPP
