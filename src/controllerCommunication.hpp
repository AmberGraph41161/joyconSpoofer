#ifndef CONTROLLERCOMMUNICATION_HPP
#define CONTROLLERCOMMUNICATION_HPP

#include "bluetoothSocket.h"

#include <atomic>
#include <thread>

class Controller
{
public:
	Controller();
	~Controller();
	void stopLoops();

private:
	const int gamepadAxisDeadZone = 100;
	const int gamepadJoystickDeadZone = 100;
	std::atomic<short> gamepadLeftJoystickX = 0;
	std::atomic<short> gamepadLeftJoystickY = 0;
	std::atomic<short> gamepadRightJoystickX = 0;
	std::atomic<short> gamepadRightJoystickY = 0;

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

	const int l2capTimeoutSeconds = 15;
	const int l2capTimeoutMicroseconds = 0;
	L2capFileDescriptors l2capFDs;
};

#endif //CONTROLLERCOMMUNICATION_HPP
