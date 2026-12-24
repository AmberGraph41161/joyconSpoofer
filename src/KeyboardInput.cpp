#include "KeyboardInput.hpp"

#include <chrono>
#include <format>
#include <libinput.h>
#include <mutex>
#include <thread>

KeyboardInput& KeyboardInput::getInstance()
{
	static KeyboardInput keyboardInput;
	return keyboardInput;
}

bool KeyboardInput::getKeyState(KeyboardInputKey key)
{
	std::lock_guard<std::mutex> lock(keyStatesMutex_);
	if(keyStates_.count(key))
	{
		return keyStates_.at(key);
	}
	return false;
}

KeyboardInput::KeyboardInput()
{
	udevContext_ = udev_new();
	if(!udevContext_)
	{
		messageQueue_.queueMessage(std::format("{} failed to create udevContext", printPrefix_));
		return;
	}

	void* userData = nullptr;
	libinputContext_ = libinput_udev_create_context(&libinputInterface, userData, udevContext_);
	if(!libinputContext_)
	{
		messageQueue_.queueMessage(std::format("{} failed to create libinputContext", printPrefix_));
		return;
	}

	if(libinput_udev_assign_seat(libinputContext_, "seat0") != 0)
	{
		messageQueue_.queueMessage(std::format("{} failed to assign libinputContext seat0", printPrefix_));
	}
	libinput_dispatch(libinputContext_);

	threadShouldRun_ = true;
	keyboardInputListenerThread_ = std::thread(&KeyboardInput::keyboardInputListenerLoop, this);
}

KeyboardInput::~KeyboardInput()
{
	libinput_unref(libinputContext_);
	udev_unref(udevContext_);
	threadShouldRun_ = false;
	keyboardInputListenerThread_.join();
}

void KeyboardInput::keyboardInputListenerLoop()
{
	while(threadShouldRun_)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(10));
		libinput_dispatch(libinputContext_);
		libinput_event* libinputEvent;
		while((libinputEvent = libinput_get_event(libinputContext_)))
		{
			libinput_event_type libinputEventType = libinput_event_get_type(libinputEvent);
			if(libinputEventType == LIBINPUT_EVENT_KEYBOARD_KEY)
			{
				libinput_event_keyboard* libinputEventKeyboard = libinput_event_get_keyboard_event(libinputEvent); //owned by libinputEvent, thus freed also when libinputEvent freed.
				uint32_t key = libinput_event_keyboard_get_key(libinputEventKeyboard);
				libinput_key_state libinputKeyState = libinput_event_keyboard_get_key_state(libinputEventKeyboard);
				if(libinputKeyState == LIBINPUT_KEY_STATE_PRESSED)
				{
					std::lock_guard<std::mutex> lock(keyStatesMutex_);
					keyStates_.insert_or_assign((KeyboardInputKey)key, true);
				} else if (libinputKeyState == LIBINPUT_KEY_STATE_RELEASED)
				{
					std::lock_guard<std::mutex> lock(keyStatesMutex_);
					keyStates_.insert_or_assign((KeyboardInputKey)key, false);
				}
			}
		}
		libinput_event_destroy(libinputEvent);
	}
}
