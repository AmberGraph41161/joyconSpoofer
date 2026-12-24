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
	MessageQueue& messageQueue_ = MessageQueue::getInstance();

	ControllerType controllerType_;
	InputReportMode inputReportMode_ = InputReportMode::Simple_HID_Mode;
	unsigned char playerLightBitField_ = 0;
	std::unique_ptr<BluezDbus> bluezDbus_;

	const int reconnectionAttemptsMax_ = 5;
	int reconnectionAttempts_ = 0;
	std::atomic<bool> connecting_ = false;
	std::atomic<bool> connected_ = false;
	std::atomic<bool> pairing_ = false;
	std::atomic<bool> paired_ = false;

	const int axisDeadZone_ = 100;
	const int joystickDeadZone_ = 10;
	std::atomic<int16_t> leftJoystickX_ = 0;
	std::atomic<int16_t> leftJoystickY_ = 0;
	std::atomic<int16_t> rightJoystickX_ = 0;
	std::atomic<int16_t> rightJoystickY_ = 0;

	std::atomic<bool> xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_ = true;
	std::chrono::time_point<std::chrono::high_resolution_clock> xboxButtonHeldDownStart_;
	std::chrono::time_point<std::chrono::high_resolution_clock> xboxButtonHeldDownStop_;

	const std::chrono::microseconds Hz15InMicroseconds_{66666}; //66666.66667
	const std::chrono::microseconds Hz60InMicroseconds_{16666}; //16666.66667
	const std::chrono::microseconds Hz120InMicroseconds_{8333}; //8333.333333
	const std::chrono::microseconds joyconTimerTickRateMicroseconds_{4960}; //4.96 milliseconds
	std::atomic<std::chrono::microseconds> HzCurrentCommunicationRate_ = Hz15InMicroseconds_;

	//right
	std::atomic<bool> Y_ = false;
	std::atomic<bool> X_ = false;
	std::atomic<bool> B_ = false;
	std::atomic<bool> A_ = false;
	std::atomic<bool> RightSR_ = false;
	std::atomic<bool> RightSL_ = false;
	std::atomic<bool> R_ = false;
	std::atomic<bool> ZR_ = false;

	//shared
	std::atomic<bool> Minus_ = false;
	std::atomic<bool> Plus_ = false;
	std::atomic<bool> RStick_ = false;
	std::atomic<bool> LStick_ = false;
	std::atomic<bool> Home_ = false;
	std::atomic<bool> Capture_ = false;
	std::atomic<bool> ChargingGrip_ = false;

	std::atomic<bool> PairButton_ = false;

	//left
	std::atomic<bool> Down_ = false;
	std::atomic<bool> Up_ = false;
	std::atomic<bool> Right_ = false;
	std::atomic<bool> Left_ = false;
	std::atomic<bool> LeftSR_ = false;
	std::atomic<bool> LeftSL_ = false;
	std::atomic<bool> L_ = false;
	std::atomic<bool> ZL_ = false;

	std::atomic<bool> keyboardEnabled_ = false;

	Color bodyColor_{0xFF, 0xFF, 0xFF};
	Color buttonsColor_{0xFF, 0x00, 0x00};
	Color leftGripColor_{0x00, 0xFF, 0x00};
	Color rightGripColor_{0x00, 0x00, 0xFF};

	bool connectToSwitch();
	bool pairToSwitch();

	char generateButtonStatusRight() const;
	char generateButtonStatusShared() const;
	char generateButtonStatusLeft() const;
	char getRandomVibratorNibble() const;

	StickHatData generateJoystickStickHatData(bool leftJoystick = true) const;

	void communicationLoop();
	void controllerAndKeyboardInputLoop();

	std::atomic<bool> threadsShouldRun_;
	std::thread communicationThread_;
	std::thread controllerAndKeyboardInputThread_;

	void closeL2capFDsIfOpen();
	const int l2capTimeoutSeconds_ = 10;
	const int l2capTimeoutMicroseconds_ = 0;
	L2capFileDescriptors l2capFDs_;

	std::string pairedSwitchMac_ = "";
	std::array<int, 6> getBigEndianPairedSwitchMac();
};

#endif //CONTROLLER_HPP
