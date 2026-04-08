#include "Controller.hpp"

#include <memory>
#include <thread>
#include <chrono>
#include <print>
#include <atomic>
#include <random>
#include <fstream>

#include <SDL3/SDL.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>

#include <sys/poll.h>

#include "BluezDbus.hpp"
#include "bluetoothSocket.h"

enum class HID_Header
{
	InputReport = 0xA1,
	OutputReport = 0xA2,
	FeatureReport = 0xA3
};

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
	Standard = 0x21, //used for subcommand replies
	NFC_IR_MCU_FW_UpdatePacket = 0x23,
	StandardFullMode = 0x30, //input reports with IMU data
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

enum class StickHatData
{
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

Controller::Controller(ControllerType controllerType)
	: controllerType(controllerType)
{
	if(controllerType == ControllerType::ProController)
	{
		//{ "Joy-Con (L)", 0x01 }, { "Joy-Con (R)", 0x02 }, { "Pro Controller", 0x03 }
		bluezDbus = std::make_unique<BluezDbus>("Pro Controller");
	} else if(controllerType == ControllerType::LeftJoycon)
	{
		bluezDbus = std::make_unique<BluezDbus>("Joy-Con (L)");
	} else
	{
		bluezDbus = std::make_unique<BluezDbus>("Joy-Con (R)");
	}

	std::fstream read;
	read.open(bluezDbus->getSavedPairedSwitchMacFilePath(), std::fstream::in);
	if(read.fail())
	{
		std::println("{} no previously paired switch MAC found", printPrefix);
	} else
	{
		std::string getlineString;
		std::getline(read, getlineString);
		if(getlineString.empty())
		{
			std::println("{} {} seems to be empty?", printPrefix, bluezDbus->getSavedPairedSwitchMacFilePath());
		} else if
		(
			//yes I know this is gross. Tuesday, March 24, 2026, 19:13:48
			(std::isalpha(getlineString[0]) || std::isdigit(getlineString[0])) &&
			(std::isalpha(getlineString[1]) || std::isdigit(getlineString[1])) &&
			(getlineString[2] == ':') &&
			(std::isalpha(getlineString[3]) || std::isdigit(getlineString[3])) &&
			(std::isalpha(getlineString[4]) || std::isdigit(getlineString[4])) &&
			(getlineString[5] == ':') &&
			(std::isalpha(getlineString[6]) || std::isdigit(getlineString[6])) &&
			(std::isalpha(getlineString[7]) || std::isdigit(getlineString[7])) &&
			(getlineString[8] == ':') &&
			(std::isalpha(getlineString[9]) || std::isdigit(getlineString[9])) &&
			(std::isalpha(getlineString[10]) || std::isdigit(getlineString[10])) &&
			(getlineString[11] == ':') &&
			(std::isalpha(getlineString[12]) || std::isdigit(getlineString[12])) &&
			(std::isalpha(getlineString[13]) || std::isdigit(getlineString[13])) &&
			(getlineString[14] == ':') &&
			(std::isalpha(getlineString[15]) || std::isdigit(getlineString[15])) &&
			(std::isalpha(getlineString[16]) || std::isdigit(getlineString[16]))
		)
		{
			pairedSwitchMac = getlineString;
			paired = true;
			std::println("{} found previously pairedSwitchMac {}", printPrefix, pairedSwitchMac);
		} else
		{
			std::println("{} invalid MAC address read: {}", printPrefix, getlineString);
		}
	}

	xboxButtonHeldDownStart = std::chrono::high_resolution_clock::now();
	xboxButtonHeldDownStop = xboxButtonHeldDownStart;

	threadsShouldRun = true;
	communicationThread = std::thread(&Controller::communicationLoop, this);
	SDL3ControllerThread = std::thread(&Controller::SDL3ControllerLoop, this);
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

	bdaddr_t localMac = getLocalMac();
	bool requestDeviceInfoReceivedAtLeastOnce = false;
	char vibratorByte = getRandomVibratorNibble();

	const std::chrono::microseconds Hz15InMicroseconds{66666}; //66666.66667
	const std::chrono::microseconds Hz60InMicroseconds{16666}; //16666.66667
	const std::chrono::microseconds Hz120InMicroseconds{8333}; //8333.333333
	const std::chrono::microseconds joyconTimerTickRateMicroseconds{4960}; //4.96 milliseconds
	std::chrono::microseconds HzCurrentCommunicationRate;
	if(controllerType == ControllerType::ProController)
	{
		HzCurrentCommunicationRate = Hz120InMicroseconds;
	} else
	{
		HzCurrentCommunicationRate = Hz60InMicroseconds;
	}

	unsigned char overflowClockTicks = 0;
	while(threadsShouldRun)
	{
		std::chrono::time_point<std::chrono::high_resolution_clock> overflowClockStart = std::chrono::high_resolution_clock::now();
		std::chrono::time_point<std::chrono::high_resolution_clock> shouldSendMessageAtTimePoint = overflowClockStart + HzCurrentCommunicationRate;

		pollfd pollFDs[2];
		int nPollFDs = 2;
		int pollTimeoutMilliseconds = 0;
		pollFDs[0].fd = l2capFDs.interruptSocketConnection;
		pollFDs[0].events = POLLIN;
		pollFDs[1].fd = l2capFDs.controlSocketConnection;
		pollFDs[1].events = POLLIN;

		if(PairButton)
		{
			PairButton = false;

			bluezDbus->removeAllSavedDevices();
			closeL2capFDsIfOpen();

			std::fstream write;
			write.open(bluezDbus->getSavedPairedSwitchMacFilePath(), std::fstream::out | std::fstream::trunc);
			if(write.fail())
			{
				std::println(stderr, "{} failed to clean file {}", printPrefix, bluezDbus->getSavedPairedSwitchMacFilePath());
			}
			pairedSwitchMac = "";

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
			bluezDbus->setDiscoverable(true);
			if(pairing)
			{
				bluezDbus->setPairable(true);
			}

			std::this_thread::sleep_for(std::chrono::milliseconds(200)); //hack. Wait, otherwise other dbus calls reset device class for some reason
			if(bluezDbus->setBluetoothClassOfDeviceToGamepadJoystick())
			{
				std::println("{} bluetooth device class change to Gamepad/Joystick", printPrefix);
			} else
			{
				std::println(stderr, "{} failed to bluetooth device class change to Gamepad/Joystick", printPrefix);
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
				paired = true;
				connected = true;
				std::println("{} {} to switch", printPrefix, pairing ? "paired" : "connected");
			}

			if(pairing)
			{
				bluezDbus->setPairable(false);
				if(!timedOut)
				{
					pairedSwitchMac = bluezDbus->getTrustAndSaveConnectedDeviceMac();
					std::println("{} trusted device {}", printPrefix, pairedSwitchMac);
				}
			}
			bluezDbus->setDiscoverable(false);

			pairing = false;
			connecting = false;
		}

		if(connected)
		{
			char interruptSocketReadBuf[64];
			char controlSocketReadBuf[64];
			std::memset(interruptSocketReadBuf, 0, sizeof(interruptSocketReadBuf));
			std::memset(controlSocketReadBuf, 0, sizeof(controlSocketReadBuf));

			int interruptSocketConnectionReadRet = -1;
			int controlSocketConnectionReadRet = -1;
			if(poll(pollFDs, nPollFDs, pollTimeoutMilliseconds) < 0)
			{
				perror("something went wrong while polling l2capFDs");
			} else
			{
				if(pollFDs[0].revents & POLLIN)
				{
					interruptSocketConnectionReadRet = read(l2capFDs.interruptSocketConnection, interruptSocketReadBuf, sizeof(interruptSocketReadBuf));
				}
				if(pollFDs[1].revents & POLLIN)
				{
					controlSocketConnectionReadRet = read(l2capFDs.controlSocketConnection, controlSocketReadBuf, sizeof(controlSocketReadBuf));
				}
			}

			if(interruptSocketConnectionReadRet == 0 || controlSocketConnectionReadRet == 0)
			{
				std::println("{} EOF reached! closing l2cap sockets", printPrefix);
				connected = false;
				closeL2capFDsIfOpen();
				if(pairLoopOnL2CapEOF)
				{
					PairButton = true;
				}
				continue;
			}

			char subcommandReplyBuf[36];
			std::memset(subcommandReplyBuf, 0, sizeof(subcommandReplyBuf));
			char receivedSubcommand = interruptSocketReadBuf[11];
			bool subcommandReceivedThisFrame = false;

			//parse outputReport
			if(interruptSocketConnectionReadRet >= 1)
			{
				std::println("Switch Message:");
				std::print("Payload: ");
				for(int x = 0; x <= 10; ++x)
				{
					std::print("0x{:02X}, ", interruptSocketReadBuf[x]);
				}
				std::println();
				std::print("Subcommand: ");
				for(int x = 11; x < 50; ++x)
				{
					std::print("0x{:02X}, ", interruptSocketReadBuf[x]);
				}
				std::println();
				std::println("------------------------------------------------------------------------------------------------------------------------");

				switch((OutputReport)interruptSocketReadBuf[1])
				{
					case OutputReport::RumbleAndSubcommand:
					{
						vibratorByte = getRandomVibratorNibble();
						subcommandReceivedThisFrame = true;
						switch((Subcommand)receivedSubcommand)
						{
							case Subcommand::GetOnlyControllerState:
							{
								std::println("Subcommand::GetOnlyControllerState");
								subcommandReplyBuf[0] = 0x80;
								subcommandReplyBuf[1] = 0x00;
								subcommandReplyBuf[2] = 0x03;
								break;
							}
							case Subcommand::BluetoothManualPairing:
							{
								break;
							}
							case Subcommand::RequestDeviceInfo:
							{
								std::println("Subcommand::RequestDeviceInfo");
								if(!requestDeviceInfoReceivedAtLeastOnce)
								{
									inputReportMode = InputReportMode::Simple_HID_Mode;
								}
								requestDeviceInfoReceivedAtLeastOnce = true;
								subcommandReplyBuf[0] = 0x82;
								subcommandReplyBuf[1] = (char)receivedSubcommand;
								subcommandReplyBuf[2] = 0x03; //firmware version
								subcommandReplyBuf[3] = 0x89; //0x8B; //firmware version
								subcommandReplyBuf[4] = (char)controllerType;
								subcommandReplyBuf[5] = 0x02; //"Seems to be always 0x02"

								//big endian order
								subcommandReplyBuf[6] = localMac.b[5];
								subcommandReplyBuf[7] = localMac.b[4];
								subcommandReplyBuf[8] = localMac.b[3];
								subcommandReplyBuf[9] = localMac.b[2];
								subcommandReplyBuf[10] = localMac.b[1];
								subcommandReplyBuf[11] = localMac.b[0];

								subcommandReplyBuf[12] = 0x01; //"Seems to be always 0x01"
								subcommandReplyBuf[13] = 0x01; //if 0x01, use spi colors, otherwise default
								break;
							}
							case Subcommand::SetInputReportMode:
							{
								std::println("Subcommand::SetInputReportMode");
								inputReportMode = (InputReportMode)interruptSocketReadBuf[12];
								break;
							}
							case Subcommand::TriggerButtonsElapsedTime:
							{
								break;
							}
							case Subcommand::GetPageListState:
							{
								break;
							}
							case Subcommand::SetHciState:
							{
								break;
							}
							case Subcommand::ResetPairingMode:
							{
								break;
							}
							case Subcommand::SetShipmentLowPowerState:
							{
								std::println("Subcommand::SetShipmentLowPowerState");
								//"takes a moment to reply"
								//sleep as hack maybe?
								//Saturday, April 04, 2026, 21:09:39
								//"Switch always replies with an ACK byte and `0x08 x00` in this situation."
								subcommandReplyBuf[0] = 0x80; //ack byte
								subcommandReplyBuf[1] = 0x08;
								subcommandReplyBuf[2] = 0x00;

								break;
							}
							case Subcommand::SpiFlashRead:
							{
								std::println("Subcommand::SpiFlashRead");
								break;
							}
							case Subcommand::SpiFlashWrite:
							{
								break;
							}
							case Subcommand::SpiSectorErase:
							{
								break;
							}
							case Subcommand::Reset_NFC_IR_MCU:
							{
								break;
							}
							case Subcommand::Set_NFC_IR_MCU_Configuration:
							{
								break;
							}
							case Subcommand::Set_NFC_IR_MCU_State:
							{
								break;
							}
							case Subcommand::SetUknownData:
							{
								break;
							}
							case Subcommand::ResetUknownData:
							{
								break;
							}
							case Subcommand::SetUknown_NFC_IR_MCU_Data:
							{
								break;
							}
							case Subcommand::Get_0x28_NFC_IR_MCU_Data:
							{
								break;
							}
							case Subcommand::Set_GPIO_PinOutputValuePort2:
							{
								break;
							}
							case Subcommand::Get_0x29_NFC_IR_MCU_Data:
							{
								break;
							}
							case Subcommand::SetPlayerLights:
							{
								std::println("Subcommand::SetPlayerLights");
								playerLight = (PlayerLight)interruptSocketReadBuf[12];
								break;
							}
							case Subcommand::GetPlayerLights:
							{
								subcommandReplyBuf[0] = 0xB0;
								subcommandReplyBuf[1] = 0x31;
								subcommandReplyBuf[2] = (char)playerLight;
								break;
							}
							case Subcommand::SetHomeLight:
							{
								break;
							}
							case Subcommand::EnableIMU:
							{
								break;
							}
							case Subcommand::Set_IMU_Sensitivity:
							{
								break;
							}
							case Subcommand::WriteTo_IMU_Registers:
							{
								break;
							}
							case Subcommand::Read_IMU_Registers:
							{
								break;
							}
							case Subcommand::EnableVibration:
							{
								break;
							}
							case Subcommand::GetRegulatedVoltage:
							{
								break;
							}
							case Subcommand::Set_GPIO_PinOutputValuePort1:
							{
								break;
							}
							case Subcommand::Set_GPIO_PinInputOutputValue:
							{
								break;
							}
							default:
							{
								subcommandReplyBuf[0] = 0x80;
								subcommandReplyBuf[1] = (char)receivedSubcommand;
								subcommandReplyBuf[2] = 0x03;
								break;
							}
						}
						break;
					}
					case OutputReport::NFC_IR_MCU_FW_UpdatePacket:
					break;
					case OutputReport::RumbleOnly:
					break;
					case OutputReport::NFC_IR_MCU_FW_RequestSpecificData:
					break;
					case OutputReport::Unknown:
					break;
				}
			}

			//set reply
			char inputReportBuf[50];
			std::memset(inputReportBuf, 0, sizeof(inputReportBuf));
			inputReportBuf[0] = (char)HID_Header::InputReport;
			if
			(
				inputReportMode == InputReportMode::StandardFullMode ||
				subcommandReceivedThisFrame
			)
			{
				inputReportBuf[1] = (char)InputReport::Standard;
				inputReportBuf[2] = (char)overflowClockTicks;
				inputReportBuf[3] = (char)((int)BatteryLevel::Full << 4);
				if(controllerType == ControllerType::ProController)
				{
					inputReportBuf[3] |= 0x00;
				} else
				{
					inputReportBuf[3] |= 0x0E;
				}

				inputReportBuf[4] = generateButtonStatusRight();
				inputReportBuf[5] = generateButtonStatusShared();
				inputReportBuf[6] = generateButtonStatusLeft();

				//left analog stick data
				inputReportBuf[7] = leftJoystickX & 0xFF;
				inputReportBuf[8] = ((leftJoystickY & 0xF) << 4) + (leftJoystickX >> 8);
				inputReportBuf[9] = leftJoystickY >> 4;

				//right analog stick data
				inputReportBuf[10] = rightJoystickX & 0xFF;
				inputReportBuf[11] = ((rightJoystickY & 0xF) << 4) + (rightJoystickX >> 8);
				inputReportBuf[12] = rightJoystickY >> 4;

				inputReportBuf[13] = vibratorByte;

				if(subcommandReceivedThisFrame)
				{
					for(size_t x = 0; x < sizeof(subcommandReplyBuf); ++x)
					{
						inputReportBuf[14 + x] = subcommandReplyBuf[x];
					}
				} else
				{
					//set imu data here
				}
			} else if(inputReportMode == InputReportMode::Simple_HID_Mode)
			{
				inputReportBuf[1] = (char)InputReport::NormalController;

				//button status
				if(controllerType == ControllerType::LeftJoycon)
				{
					inputReportBuf[2] = Down
						| (Right << 1)
						| (Left << 2)
						| (Up << 3)
						| (LeftSL << 4)
						| (LeftSR << 5);
				} else if(controllerType == ControllerType::RightJoycon)
				{
					inputReportBuf[2] = Down
						| (Right << 1)
						| (Left << 2)
						| (Up << 3)
						| (RightSL << 4)
						| (RightSR << 5);
				} else
				{
					inputReportBuf[2] = Down
						| (Right << 1)
						| (Left << 2)
						| (Up << 3)
						| (LeftSL << 4) | (LeftSR << 5)
						| (RightSL << 4) | (RightSR << 5);
				}
				inputReportBuf[3] = Minus
					| (Plus << 1)
					| (LStick << 2)
					| (RStick << 3)
					| (Home << 4)
					| (Capture << 5)
					| (L << 6) | (R << 6)
					| (ZL << 7) | (ZR << 7);

				//stick hat data
				/*
							  negative y
								   ^
								   |
				negative x <-- joystick --> positive x
								   |
								   v
							  positive y
				*/
				//y=2x, y=(1/2)x, y=-2x, y=-(1/2)x
				if(leftJoystickX == 0 && rightJoystickY == 0)
				{
					//std::println("Neutral");
					inputReportBuf[4] = (char)StickHatData::Neutral;
				} else if(abs(leftJoystickY) >= 2 * abs(leftJoystickX))
				{
					if(leftJoystickY < 0)
					{
						//std::println("Up");
						inputReportBuf[4] = (char)StickHatData::Up;
					} else
					{
						//std::println("Down");
						inputReportBuf[4] = (char)StickHatData::Down;
					}
				} else if
				(
					abs(leftJoystickY) < 2 * abs(leftJoystickX) &&
					abs(leftJoystickY) > 0.5 * abs(leftJoystickX)
				)
				{
					if(leftJoystickX > 0 && leftJoystickY > 0)
					{
						//std::println("DownRight");
						inputReportBuf[4] = (char)StickHatData::DownRight;
					} else if(leftJoystickX < 0 && leftJoystickY > 0)
					{
						//std::println("DownLeft");
						inputReportBuf[4] = (char)StickHatData::DownLeft;
					} else if(leftJoystickX < 0 && leftJoystickY < 0)
					{
						//std::println("UpLeft");
						inputReportBuf[4] = (char)StickHatData::UpLeft;
					} else if(leftJoystickX > 0 && leftJoystickY < 0)
					{
						//std::println("UpRight");
						inputReportBuf[4] = (char)StickHatData::UpRight;
					}
				} else if(abs(leftJoystickY) <= 0.5 * abs(leftJoystickX))
				{
					if(leftJoystickX < 0)
					{
						//std::println("Left");
						inputReportBuf[4] = (char)StickHatData::Left;
					} else
					{
						//std::println("Right");
						inputReportBuf[4] = (char)StickHatData::Right;
					}
				}

				//filler data idk, thats what the notes say
				inputReportBuf[5] = 0x00;
				inputReportBuf[6] = 0x80;
				inputReportBuf[7] = 0x00;
				inputReportBuf[8] = 0x80;
				inputReportBuf[9] = 0x00;
				inputReportBuf[10] = 0x80;
				inputReportBuf[11] = 0x00;
				inputReportBuf[12] = 0x80;

				//left analog stick data
				inputReportBuf[13] = (char)leftJoystickX;
				inputReportBuf[14] = (char)(leftJoystickX >> 8);
				inputReportBuf[15] = (char)leftJoystickY;
				inputReportBuf[16] = (char)(leftJoystickY >> 8);

				//right analog stick data
				inputReportBuf[17] = (char)rightJoystickX;
				inputReportBuf[18] = (char)(rightJoystickX >> 8);
				inputReportBuf[19] = (char)rightJoystickY;
				inputReportBuf[20] = (char)(rightJoystickY >> 8);
			}

			if
			(
				inputReportMode == InputReportMode::StandardFullMode ||
				subcommandReceivedThisFrame ||
				(
					inputReportMode == InputReportMode::Simple_HID_Mode &&
					(
						//right
						Y ||
						X ||
						B ||
						A ||
						RightSR ||
						RightSL ||
						R ||
						ZR ||

						//shared
						Minus ||
						Plus ||
						RStick ||
						LStick ||
						Home ||
						Capture ||
						ChargingGrip ||

						//left
						Down ||
						Up ||
						Right ||
						Left ||
						LeftSR ||
						LeftSL ||
						L ||
						ZL
					)
				)
			)
			{
				std::println("Spoofer Message:");
				std::print("Payload: ");
				for(int x = 0; x <= 13; ++x)
				{
					std::print("0x{:02X}, ", inputReportBuf[x]);
				}
				std::println();
				std::print("Subommand: ");
				for(int x = 0; x < 35; ++x)
				{
					std::print("0x{:02X}, ", subcommandReplyBuf[x]);
				}
				std::println();
				std::print("Full message: ");
				for(int x = 0; x < 50; ++x)
				{
					std::print("0x{:02X}, ", inputReportBuf[x]);
				}
				std::println();
				std::println("------------------------------------------------------------------------------------------------------------------------");

				/*
				while(std::chrono::high_resolution_clock::now() < shouldSendMessageAtTimePoint)
				{
					if(poll(pollFDs, nPollFDs, pollTimeoutMilliseconds) < 0)
					{
						perror("something went wrong while polling l2capFDs");
					} else
					{
						if(pollFDs[0].revents & POLLIN)
						{
							overflowClockEnd = std::chrono::high_resolution_clock::now();
							std::println("sleep interrupted by interruptSocketRead!");
							break;
						}
						if(pollFDs[1].revents & POLLIN)
						{
							overflowClockEnd = std::chrono::high_resolution_clock::now();
							std::println("sleep interrupted by controlSocketRead!");
							break;
						}
					}
					std::this_thread::sleep_for(std::chrono::microseconds(1)); //stupid?
				}*/
				std::this_thread::sleep_until(shouldSendMessageAtTimePoint);
				write(l2capFDs.interruptSocketConnection, inputReportBuf, sizeof(inputReportBuf));
			} else
			{
				std::this_thread::sleep_until(shouldSendMessageAtTimePoint);
			}
		} else
		{
			//!connected
			std::this_thread::sleep_for(Hz15InMicroseconds);
		}

		std::chrono::time_point<std::chrono::high_resolution_clock> overflowClockEnd = std::chrono::high_resolution_clock::now();
		overflowClockTicks += std::chrono::duration_cast<std::chrono::microseconds>(overflowClockEnd - overflowClockStart) / joyconTimerTickRateMicroseconds;
		if(connected)
		{
			//std::println("{} delta time microseconds: {}", printPrefix, std::chrono::duration_cast<std::chrono::microseconds>(overflowClockEnd - overflowClockStart));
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
							//std::println("A pressed");
							A = true;
						break;
						case SDL_GAMEPAD_BUTTON_SOUTH:
							//std::println("B pressed");
							B = true;
						break;
						case SDL_GAMEPAD_BUTTON_NORTH:
							//std::println("X pressed");
							X = true;
						break;
						case SDL_GAMEPAD_BUTTON_WEST:
							//std::println("Y pressed");
							Y = true;
						break;
						case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								//std::println("L pressed");
								L = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								//std::println("SL pressed");
								LeftSL = true;
							} else
							{
								//std::println("SL pressed");
								RightSL = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								//std::println("R pressed");
								R = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								//std::println("SR pressed");
								LeftSR = true;
							} else
							{
								//std::println("SR pressed");
								RightSR = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
							//std::println("Right pressed");
							Right = true;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
							//std::println("Down pressed");
							Down = true;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_UP:
							//std::println("Up pressed");
							Up = true;
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
							//std::println("Left pressed");
							Left = true;
						break;
						case SDL_GAMEPAD_BUTTON_LEFT_STICK:
							//std::println("Left joystick pressed");
							LStick = true;
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
							//std::println("Right joystick pressed");
							RStick = true;
						break;
						//GameSir G7 SE, double square button on left of xbox button, treat as joycon capture button
						case SDL_GAMEPAD_BUTTON_BACK:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture)
							{
								//std::println("Minus pressed");
								Minus = true;
								Capture = false;
							} else
							{
								//std::println("Capture pressed");
								Capture = true;
								Minus = false;
							}
							break;
						}
						//GameSir G7 SE, xbox button
						case SDL_GAMEPAD_BUTTON_GUIDE:
						{
							//std::println("xbox button pressed");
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
								//std::println("Plus pressed");
								Plus = true;
								Home = false;
							} else
							{
								//std::println("Home pressed");
								Home = true;
								Plus = false;
							}
							break;
						}
						default:
							//std::println("{} pressed", event.gbutton.button);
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
						case SDL_GAMEPAD_BUTTON_LEFT_STICK:
							LStick = false;
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
							RStick = false;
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
							if(abs(event.gaxis.value) > joystickDeadZone)
							{
								leftJoystickX = event.gaxis.value;
								//std::println("gamepadLeftJoystickX: {}", (short)leftJoystickX);
							} else
							{
								leftJoystickX = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFTY:
						{
							if(abs(event.gaxis.value) > joystickDeadZone)
							{
								leftJoystickY = event.gaxis.value;
								//std::println("gamepadLeftJoystickY: {}", (short)leftJoystickY);
							} else
							{
								leftJoystickY = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTX:
						{
							if(abs(event.gaxis.value) > joystickDeadZone)
							{
								rightJoystickX = event.gaxis.value;
								//std::println("gamepadRightJoystickX: {}", (short)rightJoystickX);
							} else
							{
								rightJoystickX = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTY:
						{
							if(abs(event.gaxis.value) > joystickDeadZone)
							{
								rightJoystickY = event.gaxis.value;
								//std::println("gamepadRightJoystickY: {}", (short)rightJoystickY);
							} else
							{
								rightJoystickY = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
						{
							if(event.gaxis.value > axisDeadZone)
							{
								ZL = true;
								//std::println("ZL pressed");
							} else
							{
								ZL = false;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
						{
							if(event.gaxis.value > axisDeadZone)
							{
								ZR = true;
								//std::println("ZR pressed");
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

void Controller::togglePairLoop()
{
	pairLoopOnL2CapEOF = !pairLoopOnL2CapEOF;
}

void Controller::startConnecting()
{
	connecting = true;
}

void Controller::startPairing()
{
	PairButton = true;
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
	return Y
	| (X << 1)
	| (B << 2)
	| (A << 3)
	| (RightSR << 4)
	| (RightSL << 5)
	| (R << 6)
	| (ZR << 7);
}

char Controller::generateButtonStatusShared()
{
	return Minus
	| (Plus << 1)
	| (RStick << 2)
	| (LStick << 3)
	| (Home << 4)
	| (Capture << 5)
	| (ChargingGrip << 6);
}

char Controller::generateButtonStatusLeft()
{
	return Down
	| (Up << 1)
	| (Right << 2)
	| (Left << 3)
	| (LeftSR << 4)
	| (LeftSL << 5)
	| (L << 6)
	| (ZL << 7);
}

char Controller::getRandomVibratorNibble()
{
	std::random_device randomDevice;
	std::mt19937 mt(randomDevice());
	std::uniform_int_distribution<int> dist(1, 4);
	switch(dist(mt))
	{
		case 1:
			return 0xA0;
		case 2:
			return 0xB0;
		case 3:
			return 0xC0;
	}
	return 0x90;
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

std::array<int, 6> Controller::getBigEndianPairedSwitchMac()
{
	std::array<int, 6> empty = { 0, 0, 0, 0, 0, 0 };
	if(pairedSwitchMac.empty())
	{
		return empty;
	}

	std::array<int, 6> returnArray;
	std::stringstream pairedSwitchMacStringStream(pairedSwitchMac);
	for(size_t x = 0; x < returnArray.size(); ++x)
	{
		std::string getlineString;
		std::getline(pairedSwitchMacStringStream, getlineString, ':');
		try
		{
			returnArray.at(x) = std::stoi(getlineString, nullptr, 16);
		} catch(...)
		{
			return empty;
		}
	}

	return returnArray;
}
