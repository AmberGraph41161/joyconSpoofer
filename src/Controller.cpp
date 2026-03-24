#include "Controller.hpp"

#include <thread>
#include <chrono>
#include <print>
#include <atomic>
#include <random>

#include <bluetooth/bluetooth.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>

#include "BluezDbus.hpp"
#include "bluetoothSocket.h"

enum class OutputReport
{
	RumbleAndSubcommand = 0x01,
	NFC_IR_MCU_FW_UpdatePacket = 0x03,
	RumbleOnly = 0x10,
	NFC_IR_MCU_FW_RequestSpecificData = 0x11,
	Unknown = 0x12
};

enum class InputReport
{
	NormalController = 0x3F,
	Standard = 0x21,
	NFC_IR_MCU_FW_UpdatePacket = 0x23,
	StandardFullMode = 0x30,
	NFC_IR_MCU_FW_ModePacket = 0x31,
	Uknown1 = 0x32,
	Uknown2 = 0x33,
};

enum class BatteryLevel
{
	Full = 8,        //0000 1000
	Medium = 6,      //0000 0110
	Low = 4,         //0000 0100
	Critical = 2,    //0000 0010
	Empty = 0,       //0000 0000
	Charging = 1,    //0000 0001 ???
	NotCharging = 1, //0000 0000 ???
};

enum class Subcommand
{
	GetOnlyControllerState = 0x00,
	BluetoothManualPairing = 0x01,
	RequestDeviceInfo = 0x02,
	SetInputReportMode = 0x03,
	TriggerButtonsElapsedTime = 0x04,
	GetPageListState = 0x05,
	SetHciState = 0x06,
	ResetPairingMode = 0x07,
	SetShipmentLowPowerState = 0x08,
	SpiFlashRead = 0x10,
	SpiFlashWrite = 0x11,
	SpiSectorErase = 0x12,
	Reset_NFC_IR_MCU = 0x20,
	Set_NFC_IR_MCU_Configuration = 0x21,
	Set_NFC_IR_MCU_State = 0x22,
	SetUknownData = 0x24,
	ResetUknownData = 0x25,
	SetUknown_NFC_IR_MCU_Data = 0x28,
	Get_0x28_NFC_IR_MCU_Data = 0x29,
	Set_GPIO_PinOutputValuePort2 = 0x2A,
	Get_0x29_NFC_IR_MCU_Data = 0x2B,
	SetPlayerLights = 0x30,
	GetPlayerLights = 0x31,
	SetHomeLight = 0x38,
	EnableIMU = 0x40, //6-axis-sensor
	Set_IMU_Sensitivity = 0x41,
	WriteTo_IMU_Registers = 0x42,
	Read_IMU_Registers = 0x43,
	EnableVibration = 0x48,
	GetRegulatedVoltage = 0x50,
	Set_GPIO_PinOutputValuePort1 = 0x51,
	Set_GPIO_PinInputOutputValue = 0x52
};

Controller::Controller(ControllerType controllerType, BluezDbus& bluezDbus)
	: controllerType(controllerType), bluezDbus(bluezDbus)
{
	threadsShouldRun = true;
	communicationThread = std::thread(&Controller::communicationLoop, this);
	SDL3ControllerThread = std::thread(&Controller::SDL3ControllerLoop, this);
	xboxButtonHeldDownStart = std::chrono::high_resolution_clock::now();
	xboxButtonHeldDownStop = xboxButtonHeldDownStart;
}

Controller::~Controller()
{
	threadsShouldRun = false;
	communicationThread.join();
	SDL3ControllerThread.join();
	closeL2capFDsIfOpen();
}

void Controller::communicationLoop()
{
	const std::string printPrefix = "[communicationLoop]";

	while(threadsShouldRun)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(10));

		if(PairButton)
		{
			closeL2capFDsIfOpen();
			connected = false;
			connecting = false;
			paired = false;
			pairing = true;
		}

		if
		(
			(!paired && pairing) ||
			(!connected && connecting)
		)
		{
			std::println("{} {}...", printPrefix, pairing ? "pairing" : "connecting");
			std::println("{} l2capTimeoutSeconds: {}", printPrefix, l2capTimeoutSeconds);
			std::println("{} l2capTimeoutMicroseconds: {}", printPrefix, l2capTimeoutMicroseconds);
			std::future<L2capFileDescriptors> futureL2capFDs = std::async(getBluetoothL2capSocketFileDescriptors, l2capTimeoutSeconds, l2capTimeoutMicroseconds);
			std::this_thread::sleep_for(std::chrono::milliseconds(200)); //idk. Weird race condition where l2cap sockets need to be open before discoverable and pairable, Tuesday, March 24, 2026, 00:10:29

			//discoverable and pairable dbus calls reset class of device for some reason, as of Monday, March 23, 2026, 23:53:58
			bluezDbus.setDiscoverable(true);
			if(pairing)
			{
				bluezDbus.setPairable(true);
			}

			std::this_thread::sleep_for(std::chrono::seconds(1)); //hack. Wait, otherwise other dbus calls reset device class for some reason
			if(bluezDbus.setBluetoothClassOfDeviceToGamepadJoystick())
			{
				std::println("[joyconSpoofer] bluetooth device class change to Gamepad/Joystick");
			} else
			{
				std::println(stderr, "[joyconSpoofer] failed to bluetooth device class change to Gamepad/Joystick");
			}

			l2capFDs = futureL2capFDs.get();

			bool timedOut = false;
			if
			(
				l2capFDs.controlSocket == -1 ||
				l2capFDs.controlSocketConnection == -1 ||
				l2capFDs.interruptSocket == -1 ||
				l2capFDs.interruptSocketConnection == -1
			)
			{
				timedOut = true;
				std::println("{} timed-out while trying to {} to switch", printPrefix, pairing ? "pair" : "connect");
			} else
			{
				if(pairing)
				{
					paired = true;
				} else
				{
					connected = true;
				}
				std::println("{} {} to switch", printPrefix, pairing ? "paired" : "connected");
			}

			if(pairing)
			{
				bluezDbus.setPairable(false);
				if(!timedOut)
				{
					std::println("{} trusted device {}", printPrefix, bluezDbus.getTrustAndSaveConnectedDeviceMac());
				}
			}
			bluezDbus.setDiscoverable(false);

			pairing = false;
			connecting = false;
		}
	}
}

void Controller::SDL3ControllerLoop()
{
	const std::string printPrefix = "[SDL3ControllerLoop]";

	if(!SDL_Init(SDL_INIT_GAMEPAD))
	{
		std::println(stderr, "{} failed to initialize SDL", printPrefix);
		SDL_Quit();
		return;
	}

	if(!SDL_HasGamepad())
	{
		std::println(stderr, "{} no controller connected", printPrefix);
		std::println("{} waiting for controller to be plugged in...", printPrefix);
	}
	SDL_Gamepad* gamepad = NULL;
	while(threadsShouldRun)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(10));

		SDL_Event event;
		while(SDL_PollEvent(&event))
		{
			if
			(
				event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN &&
				event.gbutton.button == SDL_GAMEPAD_BUTTON_EAST
			)
			{
				if(!paired && !pairing)
				{
					pairing = true;
				} else if(!connected && !connecting)
				{
					connecting = true;
				}
			}

			switch(event.type)
			{
				case SDL_EVENT_GAMEPAD_ADDED:
				{
					int gamepadCount;
					SDL_JoystickID* gamepadIDs = SDL_GetGamepads(&gamepadCount);
					if(gamepadIDs[0] != 0)
					{
						gamepad = SDL_OpenGamepad(gamepadIDs[0]);
						std::println("{} controller connected: {}", printPrefix, SDL_GetGamepadName(gamepad));
					} else
					{
						std::println(stderr, "{} failed to open controller", printPrefix);
					}
					SDL_free(gamepadIDs);
					break;
				}
				case SDL_EVENT_GAMEPAD_REMOVED:
				{
					std::println("{} controller disconnected: {}", printPrefix, SDL_GetGamepadName(gamepad));
					SDL_CloseGamepad(gamepad);
					break;
				}

				case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				{
					switch(event.gbutton.button)
					{
						//SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN
						case SDL_GAMEPAD_BUTTON_EAST:
							std::println("A pressed");
							A = true;
						break;
						case SDL_GAMEPAD_BUTTON_SOUTH:
							std::println("B pressed");
							B = true;
						break;
						case SDL_GAMEPAD_BUTTON_NORTH:
							std::println("X pressed");
							X = true;
						break;
						case SDL_GAMEPAD_BUTTON_WEST:
							std::println("Y pressed");
							Y = true;
						break;
						case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								std::println("L pressed");
								L = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								std::println("SL pressed");
								LeftSL = true;
							} else
							{
								std::println("SL pressed");
								RightSL = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								std::println("R pressed");
								R = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								std::println("SR pressed");
								LeftSR = true;
							} else
							{
								std::println("SR pressed");
								RightSR = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
							std::println("Right pressed");
							Right = true;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
							std::println("Down pressed");
							Down = true;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_UP:
							std::println("Up pressed");
							Up = true;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
							std::println("Left pressed");
							Left = true;
						break;
						case SDL_GAMEPAD_BUTTON_LEFT_STICK:
							std::println("Left joystick pressed");
							//noop
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
							std::println("Right joystick pressed");
							//noop
						break;
						//GameSir G7 SE, double square button on left of xbox button, treat as joycon capture button
						case SDL_GAMEPAD_BUTTON_BACK:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture)
							{
								std::println("Minus pressed");
								Minus = true;
								Capture = false;
							} else
							{
								std::println("Capture pressed");
								Capture = true;
								Minus = false;
							}
							break;
						}
						//GameSir G7 SE, xbox button
						case SDL_GAMEPAD_BUTTON_GUIDE:
						{
							std::println("xbox button pressed");
							xboxButtonHeldDownStart = std::chrono::high_resolution_clock::now();
							xboxButtonToggleShowPlusMinusOtherwiseHomeCapture = !xboxButtonToggleShowPlusMinusOtherwiseHomeCapture;
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture)
							{
								std::println("plus, minus, toggled");
							} else
							{
								std::println("home, capture, toggled");
							}
							break;
						}
						//GameSir G7 SE, triple line hamburger button, on right of xbox button, treat as joycon home button
						case SDL_GAMEPAD_BUTTON_START:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture)
							{
								std::println("Plus pressed");
								Plus = true;
								Home = false;
							} else
							{
								std::println("Home pressed");
								Home = true;
								Plus = false;
							}
							break;
						}
						default:
							std::println("{} pressed", event.gbutton.button);
						break;
					}
					break;
				}

				case SDL_EVENT_GAMEPAD_BUTTON_UP:
				{
					switch(event.gbutton.button)
					{
						case SDL_GAMEPAD_BUTTON_EAST:
							A = false;
						break;
						case SDL_GAMEPAD_BUTTON_SOUTH:
							B = false;
						break;
						case SDL_GAMEPAD_BUTTON_NORTH:
							X = false;
						break;
						case SDL_GAMEPAD_BUTTON_WEST:
							Y = false;
						break;
						case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								L = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								LeftSL = false;
							} else
							{
								RightSL = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								R = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								LeftSR = false;
							} else
							{
								RightSR = false;
							}
							break;
						}
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
							Right = false;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
							Down = false;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_UP:
							Up = false;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
							Left = false;
						break;
						case SDL_GAMEPAD_BUTTON_BACK:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture)
							{
								Minus = false;
							} else
							{
								Capture = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_GUIDE:
						{
							xboxButtonHeldDownStop = std::chrono::high_resolution_clock::now();
							std::chrono::duration<double> xboxButtonHeldDownDuration = xboxButtonHeldDownStop - xboxButtonHeldDownStart;
							if(xboxButtonHeldDownDuration >= std::chrono::seconds(3))
							{
								std::println("PairButton pressed");
								PairButton = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_START:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture)
							{
								Plus = false;
							} else
							{
								Home = false;
							}
							break;
						}
					}
					break;
				}

				case SDL_EVENT_GAMEPAD_AXIS_MOTION:
				{
					switch(event.gaxis.axis)
					{
						//SDL_GAMEPAD_AXIS_INVALID
						case SDL_GAMEPAD_AXIS_LEFTX:
						{
							if(abs(event.gaxis.value) > gamepadJoystickDeadZone)
							{
								gamepadLeftJoystickX = event.gaxis.value;
								std::println("gamepadLeftJoystickX: {}", (short)gamepadLeftJoystickX);
							} else
							{
								gamepadLeftJoystickX = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFTY:
						{
							if(abs(event.gaxis.value) > gamepadJoystickDeadZone)
							{
								gamepadLeftJoystickY = event.gaxis.value;
								std::println("gamepadLeftJoystickY: {}", (short)gamepadLeftJoystickY);
							} else
							{
								gamepadLeftJoystickY = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTX:
						{
							if(abs(event.gaxis.value) > gamepadJoystickDeadZone)
							{
								gamepadRightJoystickX = event.gaxis.value;
								std::println("gamepadRightJoystickX: {}", (short)gamepadRightJoystickX);
							} else
							{
								gamepadRightJoystickX = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTY:
						{
							if(abs(event.gaxis.value) > gamepadJoystickDeadZone)
							{
								gamepadRightJoystickY = event.gaxis.value;
								std::println("gamepadRightJoystickY: {}", (short)gamepadRightJoystickY);
							} else
							{
								gamepadRightJoystickY = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
						{
							if(event.gaxis.value > gamepadAxisDeadZone)
							{
								ZL = true;
								std::println("ZL pressed");
							} else
							{
								ZL = false;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
						{
							if(event.gaxis.value > gamepadAxisDeadZone)
							{
								ZR = true;
								std::println("ZR pressed");
							} else
							{
								ZR = false;
							}
							break;
						}
						//SDL_GAMEPAD_AXIS_COUNT
					}
					break;
				}
			}
		}
	}

	if(gamepad != NULL)
	{
		SDL_CloseGamepad(gamepad);
	}
	SDL_Quit();
}

void Controller::stopLoops()
{
	threadsShouldRun = false;
}

bool Controller::isConnecting()
{
	return connecting;
}

bool Controller::isConnected()
{
	return connected;
}

bool Controller::isPairing()
{
	return pairing;
}

bool Controller::isPaired()
{
	return paired;
}

char Controller::generateButtonStatusRight()
{
	char ret = 0;
	if(Y)
	{
		ret |= 0x01;
	}
	if(X)
	{
		ret |= 0x02;
	}
	if(B)
	{
		ret |= 0x04;
	}
	if(A)
	{
		ret |= 0x08;
	}
	if(controllerType != ControllerType::ProController)
	{
		if(RightSR)
		{
			ret |= 0x10;
		}
		if(RightSL)
		{
			ret |= 0x20;
		}
	}
	if(R)
	{
		ret |= 0x40;
	}
	if(ZR)
	{
		ret |= 0x80;
	}
	return ret;
}

char Controller::generateButtonStatusShared()
{
	char ret = 0;
	if(Minus)
	{
		ret |= 0x01;
	}
	if(Plus)
	{
		ret |= 0x02;
	}
	if(RStick)
	{
		ret |= 0x04;
	}
	if(LStick)
	{
		ret |= 0x08;
	}
	if(Home)
	{
		ret |= 0x10;
	}
	if(Capture)
	{
		ret |= 0x20;
	}
	if(ChargingGrip)
	{
		ret |= 0x80;
	}
	return ret;
}

char Controller::generateButtonStatusLeft()
{
	char ret = 0;
	if(Down)
	{
		ret |= 0x01;
	}
	if(Up)
	{
		ret |= 0x02;
	}
	if(Right)
	{
		ret |= 0x04;
	}
	if(Left)
	{
		ret |= 0x08;
	}
	if(controllerType != ControllerType::ProController)
	{
		if(LeftSR)
		{
			ret |= 0x10;
		}
		if(LeftSL)
		{
			ret |= 0x20;
		}
	}
	if(L)
	{
		ret |= 0x40;
	}
	if(ZL)
	{
		ret |= 0x80;
	}
	return ret;
}

char getRandomVibratorNibble()
{
	std::random_device randomDevice;
	std::mt19937 mt(randomDevice());
	std::uniform_int_distribution<int> dist(1, 3);
	switch(dist(mt))
	{
		case 1:
			return 0x70;
		break;
		case 2:
			return 0xC0;
		break;
	}
	return 0xB0;
}

void Controller::closeL2capFDsIfOpen()
{
	if(l2capFDs.controlSocket >= 0)
	{
		close(l2capFDs.controlSocket);
	}
	if(l2capFDs.interruptSocket >= 0)
	{
		close(l2capFDs.interruptSocket);
	}
	if(l2capFDs.controlSocketConnection >= 0)
	{
		close(l2capFDs.controlSocketConnection);
	}
	if(l2capFDs.interruptSocketConnection >= 0)
	{
		close(l2capFDs.interruptSocketConnection);
	}
}
