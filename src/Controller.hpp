#ifndef CONTROLLER_HPP

#include <atomic>
#include <thread>
#include <chrono>
#include <sdbus-c++/sdbus-c++.h>

#include "MessageQueue.hpp"
#include "bluetoothSocket.h"
#include "BluezDbus.hpp"

enum class ControllerType
{
	LeftJoycon = 0x01,
	RightJoycon = 0x02,
	ProController = 0x03
};

enum class InputReportMode
{
	ActivePolling_NFC_IR_CameraData = 0x00,
	ActivePolling_NFC_IR_MCU_ConfigurationData = 0x01,
	ActivePolling_NFC_IR_DataAndConfiguration = 0x02,
	ActivePolling_IR_CameraData = 0x03,
	MCU_UpdateStateReport = 0x23,
	StandardFullMode = 0x30,
	NFC_IR_Mode = 0x31,
	UknownMode1 = 0x33,
	UknownMode2 = 0x35,
	Simple_HID_Mode = 0x3F
};

enum class StickHatData
{
	/*
	| SL | SYNC | SR |
	| --:|:----:|:-- |
	| 7  |  0   |  1 |
	| 6  |  8   |  2 |
	| 5  |  4   |  3 |
	*/
	Up = 0,
	UpRight = 1,
	Right = 2,
	DownRight = 3,
	Down = 4,
	DownLeft = 5,
	Left = 6,
	UpLeft = 7,
	Neutral = 8
};

struct Color
{
	Color() = default;
	Color(unsigned char r, unsigned char g, unsigned char b) : r(r), g(g), b(b) {};
	bool operator==(const Color& rhs) const
	{
		if(rhs.r == r && rhs.g == g && rhs.b == b)
		{
			return true;
		}
		return false;
	}
	Color& operator=(const Color& rhs)
	{
		if(this == &rhs)
		{
			return *this;
		}
		r = rhs.r;
		g = rhs.g;
		b = rhs.b;
		return *this;
	}
	unsigned char r = 0;
	unsigned char g = 0;
	unsigned char b = 0;
};

struct ControllerButtonJoystickStates
{
	//right
	bool Y = false;
	bool X = false;
	bool B = false;
	bool A = false;
	bool RightSR = false;
	bool RightSL = false;
	bool R = false;
	bool ZR = false;

	//shared
	bool Minus = false;
	bool Plus = false;
	bool RStick = false;
	bool LStick = false;
	bool Home = false;
	bool Capture = false;
	bool ChargingGrip = false;

	bool PairButton = false;

	//left
	bool Down = false;
	bool Up = false;
	bool Right = false;
	bool Left = false;
	bool LeftSR = false;
	bool LeftSL = false;
	bool L = false;
	bool ZL = false;

	//joysticks
	StickHatData leftJoystickHatData = StickHatData::Neutral;
	StickHatData rightJoystickHatData = StickHatData::Neutral;

	//xbox toggle
	bool xboxButtonToggleShowPlusMinusOtherwiseHomeCapture = true;
};

class Controller
{
public:
	Controller(ControllerType controllerType);
	~Controller();
	void stopLoops();

	bool isConnecting() const;
	bool isConnected() const;
	bool isPairing() const;
	bool isPaired() const;

	std::chrono::microseconds getHzCurrentCommunicationRate() const;
	ControllerType getControllerType() const;
	unsigned char getPlayerLightBitField() const;
	ControllerButtonJoystickStates getControllerButtonJoystickStates() const;

	bool buttonsUpdated() const;
	bool sticksUpdated() const;

	bool isKeyboardEnabled() const;
	void setKeyboardEnabled(bool enabled);

	Color getBodyColor() const;
	Color getButtonsColor() const;
	Color getLeftGripColor() const;
	Color getRightGripColor() const;
	void setBodyColor(Color color);
	void setButtonsColor(Color color);
	void setLeftGripColor(Color color);
	void setRightGripColor(Color color);

private:
	const std::string printPrefix = "[Controller]";
	MessageQueue& messageQueue = MessageQueue::getInstance();

	ControllerType controllerType;
	InputReportMode inputReportMode = InputReportMode::Simple_HID_Mode;
	unsigned char playerLightBitField = 0;
	std::unique_ptr<BluezDbus> bluezDbus;

	const int reconnectionAttemptsMax = 5;
	int reconnectionAttempts = 0;
	std::atomic<bool> connecting = false;
	std::atomic<bool> connected = false;
	std::atomic<bool> pairing = false;
	std::atomic<bool> paired = false;

	const int axisDeadZone = 100;
	const int joystickDeadZone = 10;
	std::atomic<int16_t> leftJoystickX = 0;
	std::atomic<int16_t> leftJoystickY = 0;
	std::atomic<int16_t> rightJoystickX = 0;
	std::atomic<int16_t> rightJoystickY = 0;

	std::atomic<bool> xboxButtonToggleShowPlusMinusOtherwiseHomeCapture = true;
	std::chrono::time_point<std::chrono::high_resolution_clock> xboxButtonHeldDownStart;
	std::chrono::time_point<std::chrono::high_resolution_clock> xboxButtonHeldDownStop;

	const std::chrono::microseconds Hz15InMicroseconds{66666}; //66666.66667
	const std::chrono::microseconds Hz60InMicroseconds{16666}; //16666.66667
	const std::chrono::microseconds Hz120InMicroseconds{8333}; //8333.333333
	const std::chrono::microseconds joyconTimerTickRateMicroseconds{4960}; //4.96 milliseconds
	std::atomic<std::chrono::microseconds> HzCurrentCommunicationRate = Hz15InMicroseconds;

	//right
	std::atomic<bool> Y = false;
	std::atomic<bool> X = false;
	std::atomic<bool> B = false;
	std::atomic<bool> A = false;
	std::atomic<bool> RightSR = false;
	std::atomic<bool> RightSL = false;
	std::atomic<bool> R = false;
	std::atomic<bool> ZR = false;

	//shared
	std::atomic<bool> Minus = false;
	std::atomic<bool> Plus = false;
	std::atomic<bool> RStick = false;
	std::atomic<bool> LStick = false;
	std::atomic<bool> Home = false;
	std::atomic<bool> Capture = false;
	std::atomic<bool> ChargingGrip = false;

	std::atomic<bool> PairButton = false;

	//left
	std::atomic<bool> Down = false;
	std::atomic<bool> Up = false;
	std::atomic<bool> Right = false;
	std::atomic<bool> Left = false;
	std::atomic<bool> LeftSR = false;
	std::atomic<bool> LeftSL = false;
	std::atomic<bool> L = false;
	std::atomic<bool> ZL = false;

	std::atomic<bool> keyboardEnabled = false;

	Color bodyColor{0xFF, 0xFF, 0xFF};
	Color buttonsColor{0xFF, 0x00, 0x00};
	Color leftGripColor{0x00, 0xFF, 0x00};
	Color rightGripColor{0x00, 0x00, 0xFF};

	bool connectToSwitch();
	bool pairToSwitch();

	char generateButtonStatusRight() const;
	char generateButtonStatusShared() const;
	char generateButtonStatusLeft() const;
	char getRandomVibratorNibble() const;

	StickHatData generateJoystickStickHatData(bool leftJoystick = true) const;

	void communicationLoop();
	void controllerAndKeyboardInputLoop();

	std::atomic<bool> threadsShouldRun;
	std::thread communicationThread;
	std::thread controllerAndKeyboardInputThread;

	void closeL2capFDsIfOpen();
	const int l2capTimeoutSeconds = 10;
	const int l2capTimeoutMicroseconds = 0;
	L2capFileDescriptors l2capFDs;

	std::string pairedSwitchMac = "";
	std::array<int, 6> getBigEndianPairedSwitchMac();
};

#endif //CONTROLLER_HPP
