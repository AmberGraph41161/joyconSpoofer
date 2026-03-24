#ifndef CONTROLLER_HPP
#define CONTROLLER_HPP

#include <atomic>
#include <thread>
#include <chrono>
#include <sdbus-c++/sdbus-c++.h>

#include "bluetoothSocket.h"
#include "BluezDbus.hpp"

enum class ControllerType
{
	LeftJoycon,
	RightJoycon,
	ProController
};

class Controller
{
public:
	Controller(ControllerType controllerType, BluezDbus& bluezDbus);
	~Controller();
	void stopLoops();

	bool isConnecting();
	bool isConnected();
	bool isPairing();
	bool isPaired();

private:
	ControllerType controllerType;
	BluezDbus& bluezDbus;

	std::atomic<bool> connecting = false;
	std::atomic<bool> connected = false;
	std::atomic<bool> pairing = false;
	std::atomic<bool> paired = false;

	const int gamepadAxisDeadZone = 100;
	const int gamepadJoystickDeadZone = 100;
	std::atomic<short> gamepadLeftJoystickX = 0;
	std::atomic<short> gamepadLeftJoystickY = 0;
	std::atomic<short> gamepadRightJoystickX = 0;
	std::atomic<short> gamepadRightJoystickY = 0;

	std::atomic<bool> xboxButtonToggleShowPlusMinusOtherwiseHomeCapture = true;
	std::chrono::time_point<std::chrono::high_resolution_clock> xboxButtonHeldDownStart;
	std::chrono::time_point<std::chrono::high_resolution_clock> xboxButtonHeldDownStop;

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

	char generateButtonStatusRight();
	char generateButtonStatusShared();
	char generateButtonStatusLeft();
	char getRandomVibratorNibble();

	void communicationLoop();
	void SDL3ControllerLoop();

	std::atomic<bool> threadsShouldRun;
	std::thread communicationThread;
	std::thread SDL3ControllerThread;

	void closeL2capFDsIfOpen();
	const int l2capTimeoutSeconds = 10;
	const int l2capTimeoutMicroseconds = 0;
	L2capFileDescriptors l2capFDs;
};

#endif //CONTROLLER_HPP
