#ifndef MESSAGEQUEUE_HPP
#define MESSAGEQUEUE_HPP

#ifdef __cplusplus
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
#endif //__cplusplus

//c wrapper definitions
#ifdef __cplusplus
extern "C"
{
#endif
	void queueMessage(const char* message);
#ifdef __cplusplus
}
#endif

#endif //MESSAGEQUEUE_HPP
