#include "controllerCommunication.hpp"

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <bluetooth/bluetooth.h>
#include <chrono>
#include <print>
#include <atomic>
#include <random>

#include <sys/socket.h>
#include <sys/types.h>
#include <thread>
#include <unistd.h>
#include <stdlib.h>
#include <fcntl.h>
#include <string.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>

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

char generateButtonStatusRight
(
	bool Y,
	bool X,
	bool B,
	bool A,
	bool SR,
	bool SL,
	bool R,
	bool ZR
)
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
	if(SR)
	{
		ret |= 0x10;
	}
	if(SL)
	{
		ret |= 0x20;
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

char generateButtonStatusShared
(
	bool Minus,
	bool Plus,
	bool RStick,
	bool LStick,
	bool Home,
	bool Capture,
	bool ChargingGrip
)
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

char generateButtonStatusLeft
(
	bool Down,
	bool Up,
	bool Right,
	bool Left,
	bool SR,
	bool SL,
	bool L,
	bool ZL
)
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
	if(SR)
	{
		ret |= 0x10;
	}
	if(SL)
	{
		ret |= 0x20;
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

void controllerCommunicationLoop(std::atomic<bool>& loopShouldRun, L2capFileDescriptors l2capFDs)
{
	if(!SDL_Init(SDL_INIT_GAMEPAD))
	{
		std::println(stderr, "Failed to initialize SDL");
		SDL_Quit();
		return;
	}

	if(!SDL_HasGamepad())
	{
		std::println(stderr, "No controller connected");
		SDL_Quit();
		return;
	}

	int gamepadCount;
	SDL_JoystickID* gamepadIDs = SDL_GetGamepads(&gamepadCount);
	SDL_Gamepad* gamepad = NULL;
	for(int x = 0; x < gamepadCount; ++x)
	{
		SDL_Gamepad* gamepadInstance = SDL_OpenGamepad(gamepadIDs[x]);
		if(gamepad == NULL)
		{
			gamepad = gamepadInstance;
			std::println("Controller connected: {}", SDL_GetGamepadName(gamepad));
		}
		if(x > 0)
		{
			SDL_CloseGamepad(gamepadInstance);
		}
	}

	const int gamepadAxisDeadZone = 1000;
	short gamepadLeftJoystickX = 0;
	short gamepadLeftJoystickY = 0;
	short gamepadRightJoystickX = 0;
	short gamepadRightJoystickY = 0;

	//right joycon buttons
	bool Y = false;
	bool X = false;
	bool B = false;
	bool A = false;
	bool RightSR = false;
	bool RightSL = false;
	bool R = false;
	bool ZR = false;

	//shared joycon buttons
	bool Minus = false;
	bool Plus = false;
	bool RStick = false;
	bool LStick = false;
	bool Home = false;
	bool Capture = false;
	bool ChargingGrip = false;

	//left joycon buttons
	bool Down = false;
	bool Up = false;
	bool Right = false;
	bool Left = false;
	bool LeftSR = false;
	bool LeftSL = false;
	bool L = false;
	bool ZL = false;

	fcntl(l2capFDs.controlSocketConnection, F_SETFL, O_NONBLOCK);
	fcntl(l2capFDs.interruptSocketConnection, F_SETFL, O_NONBLOCK);

	char controlSocketReadBuffer[64];
	char controlSocketWriteBuffer[64];
	char interruptSocketReadBuffer[64];
	char interruptSocketWriteBuffer[64];

	bdaddr_t localMac = getLocalMac();
	unsigned char inputReportTimer = 0x00;

	//initial connection spam empty input reports
	//see 'nxbt/docs/Example Pairing Session.md', line 30
	char initialConnectionEmptySpamReport[50];
	memset(initialConnectionEmptySpamReport, 0, sizeof(initialConnectionEmptySpamReport));
	initialConnectionEmptySpamReport[0] = 0xA1;
	initialConnectionEmptySpamReport[1] = 0x30;
	initialConnectionEmptySpamReport[3] = 0x60;
	initialConnectionEmptySpamReport[13] = 0x80;
	for(int x = 0; x < 60; ++x)
	{
		write(l2capFDs.interruptSocketConnection, initialConnectionEmptySpamReport, sizeof(initialConnectionEmptySpamReport));
		std::this_thread::sleep_for(std::chrono::milliseconds(16)); //60Hz ~= 16.67 milliseconds
	}

	while(loopShouldRun)
	{
		SDL_Event sdlEvent;
		while(SDL_PollEvent(&sdlEvent))
		{
			switch(sdlEvent.type)
			{
				case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				{
					switch(sdlEvent.gbutton.button)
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
							std::println("L pressed");
							L = true;
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
							std::println("R pressed");
							R = true;
						break;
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
						//GameSir G7 SE, double square button on left of xbox button, treat as joycon capture button
						case SDL_GAMEPAD_BUTTON_BACK:
							std::println("Capture pressed");
							Capture = true;
						break;
						//GameSir G7 SE, xbox button
						case SDL_GAMEPAD_BUTTON_GUIDE:
							//noop
						break;
						//GameSir G7 SE, triple line hamburger button, on right of xbox button, treat as joycon home button
						case SDL_GAMEPAD_BUTTON_START:
							std::println("Home pressed");
							Home = true;
						break;
						default:
							std::println("{} pressed", sdlEvent.gbutton.button);
						break;
					}
					break;
				}
				case SDL_EVENT_GAMEPAD_BUTTON_UP:
				{
					switch(sdlEvent.gbutton.button)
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
							L = false;
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
							R = false;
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
							Capture = false;
						break;
						case SDL_GAMEPAD_BUTTON_GUIDE:
							//noop
						break;
						case SDL_GAMEPAD_BUTTON_START:
							Home = false;
						break;
					}
					break;
				}
				case SDL_EVENT_GAMEPAD_AXIS_MOTION:
				{
					switch(sdlEvent.gaxis.axis)
					{
						//SDL_GAMEPAD_AXIS_INVALID
						case SDL_GAMEPAD_AXIS_LEFTX:
						{
							gamepadLeftJoystickX = sdlEvent.gaxis.value;
							std::println("gamepadLeftJoystickX: {}", gamepadLeftJoystickX);
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFTY:
						{
							gamepadLeftJoystickY = sdlEvent.gaxis.value;
							std::println("gamepadLeftJoystickY: {}", gamepadLeftJoystickY);
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTX:
						{
							gamepadRightJoystickX = sdlEvent.gaxis.value;
							std::println("gamepadRightJoystickX: {}", gamepadRightJoystickX);
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTY:
						{
							gamepadRightJoystickY = sdlEvent.gaxis.value;
							std::println("gamepadRightJoystickY: {}", gamepadRightJoystickY);
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
						{
							if(sdlEvent.gaxis.value > gamepadAxisDeadZone)
							{
								ZL = true;
								std::println("ZL pressed");
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
						{
							if(sdlEvent.gaxis.value > gamepadAxisDeadZone)
							{
								ZR = true;
								std::println("ZR pressed");
							}
							break;
						}
						//SDL_GAMEPAD_AXIS_COUNT
					}
					break;
				}
			}
		}

		memset(controlSocketReadBuffer, 0, sizeof(controlSocketReadBuffer));
		memset(controlSocketWriteBuffer, 0, sizeof(controlSocketWriteBuffer));
		memset(interruptSocketReadBuffer, 0, sizeof(interruptSocketReadBuffer));
		memset(interruptSocketWriteBuffer, 0, sizeof(interruptSocketWriteBuffer));

		if(read(l2capFDs.controlSocketConnection, controlSocketReadBuffer, sizeof(controlSocketReadBuffer)) > 0)
		{
		}
		if(read(l2capFDs.interruptSocketConnection, interruptSocketReadBuffer, sizeof(interruptSocketReadBuffer)) > 0)
		{
			char outputReport = interruptSocketReadBuffer[0];
			char globalPacketNumber = interruptSocketReadBuffer[1];
			char rumbleData[8];
			memcpy(interruptSocketReadBuffer + 2, rumbleData, sizeof(rumbleData));
			Subcommand subcommandID = (Subcommand)interruptSocketReadBuffer[10];
			char subcommandData[53];
			memcpy(interruptSocketReadBuffer + 11, subcommandData, sizeof(subcommandData));

			if(interruptSocketReadBuffer[0] == (char)OutputReport::RumbleAndSubcommand)
			{
				interruptSocketWriteBuffer[0] = (char)InputReport::Standard;
				interruptSocketWriteBuffer[1] = ++inputReportTimer;
				interruptSocketWriteBuffer[2] = (char)((char)BatteryLevel::Full << 4) + 0x00;

				//button status
				interruptSocketWriteBuffer[3] = generateButtonStatusRight
				(
					Y,
					X,
					B,
					A,
					RightSR,
					RightSL,
					R,
					ZR
				);
				interruptSocketWriteBuffer[4] = generateButtonStatusShared
				(
					Minus,
					Plus,
					RStick,
					LStick,
					Home,
					Capture,
					ChargingGrip
				);
				interruptSocketWriteBuffer[5] = generateButtonStatusLeft
				(
					Down,
					Up,
					Right,
					Left,
					LeftSR,
					LeftSL,
					L,
					ZL
				);

				//left analog stick data
				interruptSocketWriteBuffer[6] = gamepadLeftJoystickX & 0xFF;
				interruptSocketWriteBuffer[7] = ((gamepadLeftJoystickY & 0xF) << 4) + (gamepadLeftJoystickX >> 8);
				interruptSocketWriteBuffer[8] = gamepadLeftJoystickY >> 4;

				//right analog stick data
				interruptSocketWriteBuffer[9] = gamepadRightJoystickX & 0xFF;
				interruptSocketWriteBuffer[10] = ((gamepadRightJoystickY & 0xF) << 4) + (gamepadRightJoystickX >> 8);
				interruptSocketWriteBuffer[11] = gamepadRightJoystickY >> 4;
		
				//vibrator input report
				interruptSocketWriteBuffer[12] = getRandomVibratorNibble();

				//ACK byte
				interruptSocketWriteBuffer[13] = 0x80; //MSB 1 for ACK, MSB 0 for NACK, 0x80 == 0b10000000

				//subcommand ID reply
				interruptSocketWriteBuffer[14] = (char)subcommandID;

				//subcommand reply data
				switch(subcommandID)
				{
					case Subcommand::GetOnlyControllerState:
						interruptSocketWriteBuffer[15] = 0x80;
						interruptSocketWriteBuffer[16] = 0x00;
						interruptSocketWriteBuffer[17] = 0x03;
					break;
					case Subcommand::BluetoothManualPairing:
						//not implemented
					break;
					case Subcommand::RequestDeviceInfo:
						interruptSocketWriteBuffer[15] = 0x03;
						interruptSocketWriteBuffer[16] = 0x48;
						interruptSocketWriteBuffer[17] = 0x03; //controller type, 1 = left joycon, 2 = right joycon, 3 = pro controller
						interruptSocketWriteBuffer[18] = 0x02; //always 0x02 for some reason

						//big endian joycon MAC
						interruptSocketWriteBuffer[19] = localMac.b[0];
						interruptSocketWriteBuffer[20] = localMac.b[1];
						interruptSocketWriteBuffer[21] = localMac.b[2];
						interruptSocketWriteBuffer[22] = localMac.b[3];
						interruptSocketWriteBuffer[23] = localMac.b[4];
						interruptSocketWriteBuffer[24] = localMac.b[5];

						interruptSocketWriteBuffer[25] = 0x01; //always 0x01 for some reason

						//0x01 for spi colors, otherwise default colors
						//interruptSocketWriteBuffer[26] = 0x01;
						interruptSocketWriteBuffer[26] = 0x00;
					break;
					case Subcommand::SetInputReportMode:
					break;
					case Subcommand::TriggerButtonsElapsedTime:
					break;
					case Subcommand::GetPageListState:
					break;
					case Subcommand::SetHciState:
					break;
					case Subcommand::ResetPairingMode:
					break;
					case Subcommand::SetShipmentLowPowerState:
					break;
					case Subcommand::SpiFlashRead:
					break;
					case Subcommand::SpiFlashWrite:
					break;
					case Subcommand::SpiSectorErase:
					break;
					case Subcommand::Reset_NFC_IR_MCU:
					break;
					case Subcommand::Set_NFC_IR_MCU_Configuration:
					break;
					case Subcommand::Set_NFC_IR_MCU_State:
					break;
					case Subcommand::SetUknownData:
					break;
					case Subcommand::ResetUknownData:
					break;
					case Subcommand::SetUknown_NFC_IR_MCU_Data:
					break;
					case Subcommand::Get_0x28_NFC_IR_MCU_Data:
					break;
					case Subcommand::Set_GPIO_PinOutputValuePort2:
					break;
					case Subcommand::Get_0x29_NFC_IR_MCU_Data:
					break;
					case Subcommand::SetPlayerLights:
					break;
					case Subcommand::GetPlayerLights:
					break;
					case Subcommand::SetHomeLight:
					break;
					case Subcommand::EnableIMU:
					break;
					case Subcommand::Set_IMU_Sensitivity:
					break;
					case Subcommand::WriteTo_IMU_Registers:
					break;
					case Subcommand::Read_IMU_Registers:
					break;
					case Subcommand::EnableVibration:
					break;
					case Subcommand::GetRegulatedVoltage:
					break;
					case Subcommand::Set_GPIO_PinOutputValuePort1:
					break;
					case Subcommand::Set_GPIO_PinInputOutputValue:
					break;
					default:
						interruptSocketWriteBuffer[15] = 0x80;
						interruptSocketWriteBuffer[16] = 0x00;
						interruptSocketWriteBuffer[17] = 0x03;
					break;
				}

				write(l2capFDs.interruptSocketConnection, interruptSocketWriteBuffer, sizeof(interruptSocketWriteBuffer));
			}
		}

		//write(l2capFDs.interruptSocketConnection, interruptSocketConnectionWriteBuffer, );
	}

	//cleanup sdl
	SDL_CloseGamepad(gamepad);
	SDL_Quit();
}
