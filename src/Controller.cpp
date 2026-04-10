#include "Controller.hpp"

#include <limits>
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

enum class SpiFlashReadMemoryAddress
{
	SerialNumber = 0x6000,
	Colors = 0x6050,
	FactorySensorAndStickDeviceParameters = 0x6080,
	FactoryStickDeviceParameters2 = 0x6098,
	UserAnalogSticksCalibration = 0x8010,
	FactoryAnalogStickCalibrationAndcolors = 0x603D,
	FactoryConfigurationAndCalibration2 = 0x6020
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
	std::chrono::microseconds HzCurrentCommunicationRate = Hz15InMicroseconds;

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
			(!connected && connecting) ||
			(paired && connecting)
		)
		{
			if(paired && connecting)
			{
				std::println("{} attempting reconnection...", printPrefix);
				if(controllerType == ControllerType::ProController)
				{
					//HzCurrentCommunicationRate = Hz120InMicroseconds; //too fast idk why either
					HzCurrentCommunicationRate = Hz60InMicroseconds;
				} else
				{
					HzCurrentCommunicationRate = Hz60InMicroseconds;
				}
			}
			std::println("{} {}...", printPrefix, pairing ? "pairing" : "connecting");
			std::println("{} l2capTimeoutSeconds: {}", printPrefix, l2capTimeoutSeconds);
			std::println("{} l2capTimeoutMicroseconds: {}", printPrefix, l2capTimeoutMicroseconds);
			std::future<L2capFileDescriptors> futureL2capFDs = std::async
			(
				getBluetoothL2capSocketFileDescriptors,
				l2capTimeoutSeconds,
				l2capTimeoutMicroseconds,
				pairedSwitchMac.size() == 0 ? nullptr : pairedSwitchMac.c_str() //ugly. fix later. Thursday, April 09, 2026, 12:44:20
			);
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
				connecting = true; //bad bad bad, fix later since bad loop, but works for now Thursday, April 09, 2026, 23:19:22
				continue;
			}

			char subcommandReplyBuf[36];
			std::memset(subcommandReplyBuf, 0, sizeof(subcommandReplyBuf));
			char receivedSubcommand = interruptSocketReadBuf[11];
			bool subcommandReceivedThisFrame = false;

			//parse outputReport
			if(interruptSocketConnectionReadRet >= 1)
			{
				/*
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
				*/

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
								std::println("Subcommand::BluetoothManualPairing");
								//char pairRequestType = interruptSocketReadBuf[2];
								//char receivedSubcommand = interruptSocketReadBuf[11];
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
								if(inputReportMode == InputReportMode::StandardFullMode)
								{
									if(controllerType == ControllerType::ProController)
									{
										//HzCurrentCommunicationRate = Hz120InMicroseconds;
									} else
									{
										//HzCurrentCommunicationRate = Hz60InMicroseconds;
									}
								} else if(inputReportMode == InputReportMode::Simple_HID_Mode)
								{
									HzCurrentCommunicationRate = Hz15InMicroseconds;
								}
								subcommandReplyBuf[0] = 0x80; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;
								break;
							}
							case Subcommand::TriggerButtonsElapsedTime:
							{
								std::println("Subcommand::TriggerButtonsElapsedTime");
								subcommandReplyBuf[0] = 0x83; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;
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
								uint32_t bigEndianSpiFlashReadMemoryAddress = 0;
								bigEndianSpiFlashReadMemoryAddress |= interruptSocketReadBuf[12];
								bigEndianSpiFlashReadMemoryAddress |= ((uint32_t)interruptSocketReadBuf[13] << 8);
								bigEndianSpiFlashReadMemoryAddress |= ((uint32_t)interruptSocketReadBuf[14] << 16);
								bigEndianSpiFlashReadMemoryAddress |= ((uint32_t)interruptSocketReadBuf[15] << 24);
								unsigned char lengthOfSpiFlashRead = interruptSocketReadBuf[16]; //max value of 0x1D
								std::println("bigEndianSpiFlashReadMemoryAddress: {}", bigEndianSpiFlashReadMemoryAddress);
								std::println("lengthOfSpiFlashRead: {}", lengthOfSpiFlashRead);

								subcommandReplyBuf[0] = 0x90; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;

								//echo back the spi flash read little endian memory address
								subcommandReplyBuf[2] = interruptSocketReadBuf[12];
								subcommandReplyBuf[3] = interruptSocketReadBuf[13];
								subcommandReplyBuf[4] = interruptSocketReadBuf[14];
								subcommandReplyBuf[5] = interruptSocketReadBuf[15];

								//echo back the spi flash read data length
								subcommandReplyBuf[6] = interruptSocketReadBuf[16];

								if(bigEndianSpiFlashReadMemoryAddress == (uint32_t)SpiFlashReadMemoryAddress::SerialNumber)
								{
									//Serial number in non-extended ASCII
									//If first byte is >= `x80`, no S/N.
									//If a byte is `00` `NUL`, skip.
									//Max 15 chars, if 16 chars last one is skipped.
									/*
									std::random_device randomDevice;
									std::mt19937 mt(randomDevice());
									std::uniform_int_distribution<int> oneOrTwo{1, 2};
									std::uniform_int_distribution<char> uppercaseChars{'A', 'Z'};
									std::uniform_int_distribution<char> integerChars{'0', '9'};
									for(int x = 0; x < 15; ++x)
									{
										subcommandReplyBuf[7 + x] = oneOrTwo(mt) == 1 ? uppercaseChars(mt) : integerChars(mt);
									}
									*/
									for(int x = 0; x < 16; ++x)
									{
										//"avoid check" no idea if that means switch is picky about static serial number or not
										subcommandReplyBuf[7 + x] = 0xFF;
									}
								} else if(bigEndianSpiFlashReadMemoryAddress == (uint32_t)SpiFlashReadMemoryAddress::Colors)
								{
									//body color RGB
									subcommandReplyBuf[7] = bodyColor.r;
									subcommandReplyBuf[8] = bodyColor.g;
									subcommandReplyBuf[9] = bodyColor.b;

									//buttons color RGB
									subcommandReplyBuf[10] = buttonsColor.r;
									subcommandReplyBuf[11] = buttonsColor.g;
									subcommandReplyBuf[12] = buttonsColor.b;

									if(controllerType == ControllerType::ProController)
									{
										//left grip color RGB
										subcommandReplyBuf[13] = leftGripColor.r;
										subcommandReplyBuf[14] = leftGripColor.g;
										subcommandReplyBuf[15] = leftGripColor.b;

										//right grip color RGB
										subcommandReplyBuf[16] = rightGripColor.r;
										subcommandReplyBuf[17] = rightGripColor.g;
										subcommandReplyBuf[18] = rightGripColor.b;
									} else
									{
										//default joycon RGB color
										subcommandReplyBuf[13] = 0xFF;
										subcommandReplyBuf[14] = 0xFF;
										subcommandReplyBuf[15] = 0xFF;

										//default joycon ARGB color
										subcommandReplyBuf[16] = 0xFF;
										subcommandReplyBuf[17] = 0xFF;
										subcommandReplyBuf[18] = 0xFF;
										subcommandReplyBuf[19] = 0xFF;
									}
								} else if
								(
									bigEndianSpiFlashReadMemoryAddress == (uint32_t)SpiFlashReadMemoryAddress::FactorySensorAndStickDeviceParameters ||
									bigEndianSpiFlashReadMemoryAddress == (uint32_t)SpiFlashReadMemoryAddress::FactoryStickDeviceParameters2
								)
								{
									//factory sensor and stick device parameters
									if(controllerType == ControllerType::ProController)
									{
										subcommandReplyBuf[7] = 0x50;
										subcommandReplyBuf[8] = 0xFD;
										subcommandReplyBuf[9] = 0x00;
										subcommandReplyBuf[10] = 0x00;
										subcommandReplyBuf[11] = 0xC6;
										subcommandReplyBuf[12] = 0x0F;
									} else
									{
										subcommandReplyBuf[7] = 0x5E;
										subcommandReplyBuf[8] = 0x01;
										subcommandReplyBuf[9] = 0x00;
										subcommandReplyBuf[10] = 0x00;
										if(controllerType == ControllerType::LeftJoycon)
										{
											subcommandReplyBuf[11] = 0xF1;
											subcommandReplyBuf[12] = 0x0F;
										} else
										{
											subcommandReplyBuf[11] = 0x0F;
											subcommandReplyBuf[12] = 0xF0;
										}
									}

									//stick params, unused
									subcommandReplyBuf[13] = 0x0F;
									subcommandReplyBuf[14] = 0x30;
									subcommandReplyBuf[15] = 0x61;

									//stick params, dead zone/range ratio
									subcommandReplyBuf[16] = controllerType == ControllerType::ProController ? 0x96 : 0xAE;
									subcommandReplyBuf[17] = 0x30;
									subcommandReplyBuf[18] = 0xF3;

									//stick params, x/y ?
									subcommandReplyBuf[16] = 0xD4;
									subcommandReplyBuf[17] = 0x14;
									subcommandReplyBuf[18] = 0x54;

									//stick params, x/y ?
									subcommandReplyBuf[19] = 0x41;
									subcommandReplyBuf[20] = 0x15;
									subcommandReplyBuf[21] = 0x54;

									//stick params, x/y ?
									subcommandReplyBuf[22] = 0xC7;
									subcommandReplyBuf[23] = 0x79;
									subcommandReplyBuf[24] = 0x9C;

									//stick params, x/y ?
									subcommandReplyBuf[25] = 0x33;
									subcommandReplyBuf[26] = 0x36;
									subcommandReplyBuf[27] = 0x63;
								} else if(bigEndianSpiFlashReadMemoryAddress == (uint32_t)SpiFlashReadMemoryAddress::UserAnalogSticksCalibration)
								{
									//user analog sticks cailbration
									//null user calibration
									for(int x = 0; x < 24; ++x)
									{
										subcommandReplyBuf[7 + x] = 0xFF;
									}
								} else if(bigEndianSpiFlashReadMemoryAddress == (uint32_t)SpiFlashReadMemoryAddress::FactoryAnalogStickCalibrationAndcolors)
								{
									//factory analog stick calibration

									//left stick
									if(controllerType != ControllerType::RightJoycon)
									{
										subcommandReplyBuf[7] = 0xBA;
										subcommandReplyBuf[8] = 0xF5;
										subcommandReplyBuf[9] = 0x62;
										subcommandReplyBuf[10] = 0x6F;
										subcommandReplyBuf[11] = 0xC8;
										subcommandReplyBuf[12] = 0x77;
										subcommandReplyBuf[13] = 0xED;
										subcommandReplyBuf[14] = 0x95;
										subcommandReplyBuf[15] = 0x5B;
									} else
									{
										for(int x = 0; x < 9; ++x)
										{
											subcommandReplyBuf[7 + x] = 0xFF;
										}
									}

									//right stick calibration
									if(controllerType != ControllerType::LeftJoycon)
									{
										subcommandReplyBuf[16] = 0x16;
										subcommandReplyBuf[17] = 0xD8;
										subcommandReplyBuf[18] = 0x7D;
										subcommandReplyBuf[19] = 0xF2;
										subcommandReplyBuf[20] = 0xB5;
										subcommandReplyBuf[21] = 0x5F;
										subcommandReplyBuf[22] = 0x86;
										subcommandReplyBuf[23] = 0x65;
										subcommandReplyBuf[24] = 0x5E;
									} else
									{
										for(int x = 0; x < 9; ++x)
										{
											subcommandReplyBuf[16 + x] = 0xFF;
										}
									}

									//spacer byte
									subcommandReplyBuf[25] = 0xFF;

									//body colors
									subcommandReplyBuf[26] = bodyColor.r;
									subcommandReplyBuf[27] = bodyColor.g;
									subcommandReplyBuf[28] = bodyColor.b;

									//buttons color RGB
									subcommandReplyBuf[29] = buttonsColor.r;
									subcommandReplyBuf[30] = buttonsColor.g;
									subcommandReplyBuf[31] = buttonsColor.b;
								} else if(bigEndianSpiFlashReadMemoryAddress == (uint32_t)SpiFlashReadMemoryAddress::FactoryConfigurationAndCalibration2)
								{
									//Acceleration origin position
									subcommandReplyBuf[7] = 0xD3;
									subcommandReplyBuf[8] = 0xFF;
									subcommandReplyBuf[9] = 0xD5;
									subcommandReplyBuf[10] = 0xFF;
									subcommandReplyBuf[11] = 0x55;
									subcommandReplyBuf[12] = 0x01;

									//Acceleration sensitivity coefficient
									subcommandReplyBuf[13] = 0x00;
									subcommandReplyBuf[14] = 0x40;
									subcommandReplyBuf[15] = 0x00;
									subcommandReplyBuf[16] = 0x40;
									subcommandReplyBuf[17] = 0x00;
									subcommandReplyBuf[18] = 0x40;

									//Gyro origin when still
									subcommandReplyBuf[19] = 0x19;
									subcommandReplyBuf[20] = 0x00;
									subcommandReplyBuf[21] = 0xDD;
									subcommandReplyBuf[22] = 0xFF;
									subcommandReplyBuf[23] = 0xDC;
									subcommandReplyBuf[24] = 0xFF;

									//Gyro sensitivity coefficient
									subcommandReplyBuf[25] = 0x3B;
									subcommandReplyBuf[26] = 0x34;
									subcommandReplyBuf[27] = 0x3B;
									subcommandReplyBuf[28] = 0x34;
									subcommandReplyBuf[29] = 0x3B;
									subcommandReplyBuf[30] = 0x34;
								}

								//switch shouldn't try to access out of range memory?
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
								std::println("Subcommand::Set_NFC_IR_MCU_Configuration");
								subcommandReplyBuf[0] = 0xA0; //ack
								subcommandReplyBuf[1] = 0x20;

								//data?
								subcommandReplyBuf[2] = 0x01;
								subcommandReplyBuf[2] = 0x00;
								subcommandReplyBuf[2] = 0xFF;
								subcommandReplyBuf[2] = 0x00;
								subcommandReplyBuf[2] = 0x08;
								subcommandReplyBuf[2] = 0x00;
								subcommandReplyBuf[2] = 0x1B;
								subcommandReplyBuf[2] = 0x01;

								subcommandReplyBuf[35] = 0xC8;
								break;
							}
							case Subcommand::Set_NFC_IR_MCU_State:
							{
								std::println("Subcommand::Set_NFC_IR_MCU_State");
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
								subcommandReplyBuf[0] = 0x80; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;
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
								std::println("Subcommand::EnableIMU");
								subcommandReplyBuf[0] = 0x80; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;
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
								std::println("Subcommand::EnableVibration");
								subcommandReplyBuf[0] = 0x80; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;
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
					{
						std::println("OutputReport::RumbleOnly");
						//noop
						//don't respond?
						break;
					}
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

				//magic stick calibration numbers. Find out where these come from. Friday, April 10, 2026, 00:40:03
				const int16_t leftStickCalibrationCenterX = 2159;
				const int16_t leftStickCalibrationCenterY = 1916;
				const int16_t leftStickCalibrationMinX = -1466;
				const int16_t leftStickCalibrationMaxX = 1517;
				const int16_t leftStickCalibrationMinY = -1583;
				const int16_t leftStickCalibrationMaxY = 1465;

				const int16_t rightStickCalibrationCenterX = 2070;
				const int16_t rightStickCalibrationCenterY = 2013;
				const int16_t rightStickCalibrationMinX = -1522;
				const int16_t rightStickCalibrationMaxX = 1414;
				const int16_t rightStickCalibrationMinY = -1531;
				const int16_t rightStickCalibrationMaxY = 1510;

				//left analog stick data
				double leftJoystickXRatio = ((double)leftJoystickX / std::numeric_limits<int16_t>::max());
				double leftJoystickYRatio = -1 * (double)leftJoystickY / std::numeric_limits<int16_t>::max(); //??? joycon inverts already inverted y axis...? Friday, April 10, 2026, 00:51:30

				uint16_t leftJoystickXInJoyconFormat;
				if(leftJoystickXRatio < 0)
				{
					leftJoystickXInJoyconFormat = (std::abs(leftJoystickXRatio) * leftStickCalibrationMinX) + leftStickCalibrationCenterX;
				} else
				{
					leftJoystickXInJoyconFormat = (std::abs(leftJoystickXRatio) * leftStickCalibrationMaxX) + leftStickCalibrationCenterX;
				}
				uint16_t leftJoystickYInJoyconFormat;
				if(leftJoystickYRatio < 0)
				{
					leftJoystickYInJoyconFormat = (std::abs(leftJoystickYRatio) * leftStickCalibrationMinY) + leftStickCalibrationCenterY;
				} else
				{
					leftJoystickYInJoyconFormat = (std::abs(leftJoystickYRatio) * leftStickCalibrationMaxY) + leftStickCalibrationCenterY;
				}

				inputReportBuf[7] = leftJoystickXInJoyconFormat & 0xFF;
				inputReportBuf[8] = ((leftJoystickYInJoyconFormat & 0xF) << 4) + (leftJoystickXInJoyconFormat >> 8);
				inputReportBuf[9] = leftJoystickYInJoyconFormat >> 4;

				//right analog stick data
				double rightJoystickXRatio = (double)rightJoystickX / std::numeric_limits<int16_t>::max();
				double rightJoystickYRatio = -1 * (double)rightJoystickY / std::numeric_limits<int16_t>::max();
				uint16_t rightJoystickXInJoyconFormat;
				if(rightJoystickXRatio < 0)
				{
					rightJoystickXInJoyconFormat = (std::abs(rightJoystickXRatio) * rightStickCalibrationMinX) + rightStickCalibrationCenterX;
				} else
				{
					rightJoystickXInJoyconFormat = (std::abs(rightJoystickXRatio) * rightStickCalibrationMaxX) + rightStickCalibrationCenterX;
				}
				uint16_t rightJoystickYInJoyconFormat;
				if(rightJoystickYRatio < 0)
				{
					rightJoystickYInJoyconFormat = (std::abs(rightJoystickYRatio) * rightStickCalibrationMinY) + rightStickCalibrationCenterY;
				} else
				{
					rightJoystickYInJoyconFormat = (std::abs(rightJoystickYRatio) * rightStickCalibrationMaxY) + rightStickCalibrationCenterY;
				}

				inputReportBuf[10] = rightJoystickXInJoyconFormat & 0xFF;
				inputReportBuf[11] = ((rightJoystickYInJoyconFormat & 0xF) << 4) + (rightJoystickXInJoyconFormat >> 8);
				inputReportBuf[12] = rightJoystickYInJoyconFormat >> 4;

				std::println("-------------------------------------------------------------------------------------");
				std::println("leftJoystickXRatio: {}", leftJoystickXRatio);
				std::println("leftJoystickYRatio: {}", leftJoystickYRatio);
				std::println("rightJoystickXRatio: {}", rightJoystickXRatio);
				std::println("rightJoystickYRatio: {}", rightJoystickYRatio);
				std::println("leftJoystickXInJoyconFormat: {}", leftJoystickXInJoyconFormat);
				std::println("leftJoystickYInJoyconFormat: {}", leftJoystickYInJoyconFormat);
				std::println("rightJoystickXInJoyconFormat: {}", rightJoystickXInJoyconFormat);
				std::println("rightJoystickYInJoyconFormat: {}", rightJoystickYInJoyconFormat);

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
					inputReportBuf[4] = (char)StickHatData::Neutral;
				} else if(abs(leftJoystickY) >= 2 * abs(leftJoystickX))
				{
					if(leftJoystickY < 0)
					{
						inputReportBuf[4] = (char)StickHatData::Up;
					} else
					{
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
						inputReportBuf[4] = (char)StickHatData::DownRight;
					} else if(leftJoystickX < 0 && leftJoystickY > 0)
					{
						inputReportBuf[4] = (char)StickHatData::DownLeft;
					} else if(leftJoystickX < 0 && leftJoystickY < 0)
					{
						inputReportBuf[4] = (char)StickHatData::UpLeft;
					} else if(leftJoystickX > 0 && leftJoystickY < 0)
					{
						inputReportBuf[4] = (char)StickHatData::UpRight;
					}
				} else if(abs(leftJoystickY) <= 0.5 * abs(leftJoystickX))
				{
					if(leftJoystickX < 0)
					{
						inputReportBuf[4] = (char)StickHatData::Left;
					} else
					{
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
				uint16_t leftJoystickXInJoyconFormat = leftJoystickX + std::numeric_limits<int16_t>::max();
				uint16_t leftJoystickYInJoyconFormat = leftJoystickY + std::numeric_limits<int16_t>::max();
				inputReportBuf[13] = (char)leftJoystickXInJoyconFormat;
				inputReportBuf[14] = (char)(leftJoystickXInJoyconFormat >> 8);
				inputReportBuf[15] = (char)leftJoystickYInJoyconFormat;
				inputReportBuf[16] = (char)(leftJoystickYInJoyconFormat >> 8);

				//right analog stick data
				uint16_t rightJoystickXInJoyconFormat = rightJoystickX + std::numeric_limits<int16_t>::max();
				uint16_t rightJoystickYInJoyconFormat = rightJoystickY + std::numeric_limits<int16_t>::max();
				inputReportBuf[17] = (char)rightJoystickXInJoyconFormat;
				inputReportBuf[18] = (char)(rightJoystickXInJoyconFormat >> 8);
				inputReportBuf[19] = (char)rightJoystickYInJoyconFormat;
				inputReportBuf[20] = (char)(rightJoystickYInJoyconFormat >> 8);
			}

			if
			(
				inputReportMode == InputReportMode::StandardFullMode ||
				subcommandReceivedThisFrame ||
				(
					inputReportMode == InputReportMode::Simple_HID_Mode &&
					buttonsUpdated()
				)
			)
			{
				/*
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
				*/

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
						{
							if(controllerType == ControllerType::ProController)
							{
								A = true;
							} else if (controllerType == ControllerType::LeftJoycon)
							{
								//don't forget that joycons are sideways
								Down = true;
							} else
							{
								X = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_SOUTH:
						{
							if(controllerType == ControllerType::ProController)
							{
								B = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Left = true;
							} else
							{
								A = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_NORTH:
						{
							if(controllerType == ControllerType::ProController)
							{
								X = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Right = true;
							} else
							{
								Y = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_WEST:
						{
							if(controllerType == ControllerType::ProController)
							{
								Y = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Up = true;
							} else
							{
								B = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								L = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								LeftSL = true;
							} else
							{
								RightSL = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
						{
							if(controllerType == ControllerType::ProController)
							{
								R = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								LeftSR = true;
							} else
							{
								RightSR = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
						{
							if(controllerType == ControllerType::ProController)
							{
								Right = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Down = true;
							} else
							{
								X = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
						{
							if(controllerType == ControllerType::ProController)
							{
								Down = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Left = true;
							} else
							{
								A = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_UP:
						{
							if(controllerType == ControllerType::ProController)
							{
								Up = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Right = true;
							} else
							{
								X = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
						{
							if(controllerType == ControllerType::ProController)
							{
								Left = true;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Up = true;
							} else
							{
								B = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_LEFT_STICK:
							LStick = true;
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
							RStick = true;
						break;
						case SDL_GAMEPAD_BUTTON_BACK:
						{
							//GameSir G7 SE, double square button on left of xbox button, treat as joycon capture button
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture)
							{
								Minus = true;
								Capture = false;
							} else
							{
								Capture = true;
								Minus = false;
							}
							break;
						}
						//GameSir G7 SE, xbox button
						case SDL_GAMEPAD_BUTTON_GUIDE:
						{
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
								Plus = true;
								Home = false;
							} else
							{
								Home = true;
								Plus = false;
							}
							break;
						}
						default:
						break;
					}
					break;
				}

				case SDL_EVENT_GAMEPAD_BUTTON_UP:
				{
					switch(event.gbutton.button)
					{
						case SDL_GAMEPAD_BUTTON_EAST:
						{
							if(controllerType == ControllerType::ProController)
							{
								A = false;
							} else if (controllerType == ControllerType::LeftJoycon)
							{
								Down = false;
							} else
							{
								X = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_SOUTH:
						{
							if(controllerType == ControllerType::ProController)
							{
								B = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Left = false;
							} else
							{
								A = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_NORTH:
						{
							if(controllerType == ControllerType::ProController)
							{
								X = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Right = false;
							} else
							{
								Y = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_WEST:
						{
							if(controllerType == ControllerType::ProController)
							{
								Y = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Up = false;
							} else
							{
								B = false;
							}
							break;
						}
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
						{
							if(controllerType == ControllerType::ProController)
							{
								Down = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Left = false;
							} else
							{
								A = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_UP:
						{
							if(controllerType == ControllerType::ProController)
							{
								Up = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Right = false;
							} else
							{
								X = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
						{
							if(controllerType == ControllerType::ProController)
							{
								Left = false;
							} else if(controllerType == ControllerType::LeftJoycon)
							{
								Up = false;
							} else
							{
								B = false;
							}
							break;
						}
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

Color Controller::getBodyColor()
{
	return bodyColor;
}

PlayerLight Controller::getPlayerLight()
{
	return playerLight;
}

Color Controller::getButtonsColor()
{
	return buttonsColor;
}

Color Controller::getLeftGripColor()
{
	return leftGripColor;
}

Color Controller::getRightGripColor()
{
	return rightGripColor;
}

void Controller::setBodyColor(Color color)
{
	bodyColor = color;
}

void Controller::setButtonsColor(Color color)
{
	buttonsColor = color;
}

void Controller::setLeftGripColor(Color color)
{
	leftGripColor = color;
}

void Controller::setRightGripColor(Color color)
{
	rightGripColor = color;
}



bool Controller::buttonsUpdated()
{
	static bool prevState_Y = false;
	static bool prevState_X = false;
	static bool prevState_B = false;
	static bool prevState_A = false;
	static bool prevState_RightSR = false;
	static bool prevState_RightSL = false;
	static bool prevState_R = false;
	static bool prevState_ZR = false;

	//shared
	static bool prevState_Minus = false;
	static bool prevState_Plus = false;
	static bool prevState_RStick = false;
	static bool prevState_LStick = false;
	static bool prevState_Home = false;
	static bool prevState_Capture = false;
	static bool prevState_ChargingGrip = false;

	//left
	static bool prevState_Down = false;
	static bool prevState_Up = false;
	static bool prevState_Right = false;
	static bool prevState_Left = false;
	static bool prevState_LeftSR = false;
	static bool prevState_LeftSL = false;
	static bool prevState_L = false;
	static bool prevState_ZL = false;

	if
	(
		//right
		prevState_Y != Y ||
		prevState_X != X ||
		prevState_B != B ||
		prevState_A != A ||
		prevState_RightSR != RightSR ||
		prevState_RightSL != RightSL ||
		prevState_R != R ||
		prevState_ZR != ZR ||

		//shared
		prevState_Minus != Minus ||
		prevState_Plus != Plus ||
		prevState_RStick != RStick ||
		prevState_LStick != LStick ||
		prevState_Home != Home ||
		prevState_Capture != Capture ||
		prevState_ChargingGrip != ChargingGrip ||

		//left
		prevState_Down != Down ||
		prevState_Up != Up ||
		prevState_Right != Right ||
		prevState_Left != Left ||
		prevState_LeftSR != LeftSR ||
		prevState_LeftSL != LeftSL ||
		prevState_L != L ||
		prevState_ZL != ZL
	)
	{
		//right
		prevState_Y = Y;
		prevState_X = X;
		prevState_B = B;
		prevState_A = A;
		prevState_RightSR = RightSR;
		prevState_RightSL = RightSL;
		prevState_R = R;
		prevState_ZR = ZR;

		//shared
		prevState_Minus = Minus;
		prevState_Plus = Plus;
		prevState_RStick = RStick;
		prevState_LStick = LStick;
		prevState_Home = Home;
		prevState_Capture = Capture;
		prevState_ChargingGrip = ChargingGrip;

		//left
		prevState_Down = Down;
		prevState_Up = Up;
		prevState_Right = Right;
		prevState_Left = Left;
		prevState_LeftSR = LeftSR;
		prevState_LeftSL = LeftSL;
		prevState_L = L;
		prevState_ZL = ZL;

		return true;
	}

	return false;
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
