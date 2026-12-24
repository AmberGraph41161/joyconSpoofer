#include "Controller.hpp"

#include <limits>
#include <memory>
#include <thread>
#include <chrono>
#include <atomic>
#include <random>
#include <fstream>

#include <SDL3/SDL.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>
#include <SDL3/SDL_joystick.h>

#include <sys/poll.h>

#include "BluezDbus.hpp"
#include "KeyboardInput.hpp"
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

Controller::Controller(ControllerType controllerType)
	: controllerType_(controllerType)
{
	if(controllerType == ControllerType::ProController)
	{
		bluezDbus_ = std::make_unique<BluezDbus>("Pro Controller");
	} else if(controllerType == ControllerType::LeftJoycon)
	{
		bluezDbus_ = std::make_unique<BluezDbus>("Joy-Con (L)");
	} else
	{
		bluezDbus_ = std::make_unique<BluezDbus>("Joy-Con (R)");
	}

	//important! Tuesday, April 14, 2026, 22:22:29
	l2capFDs_.controlSocket = -1;
	l2capFDs_.interruptSocket = -1;

	std::fstream read;
	read.open(bluezDbus_->getSavedPairedSwitchMacFilePath(), std::fstream::in);
	if(read.fail())
	{
		messageQueue_.queueMessage(std::format("{} no previously paired switch MAC found", printPrefix));
	} else
	{
		std::string getlineString;
		std::getline(read, getlineString);
		if(getlineString.empty())
		{
			messageQueue_.queueMessage(std::format("{} {} seems to be empty?", printPrefix, bluezDbus_->getSavedPairedSwitchMacFilePath()));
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
			pairedSwitchMac_ = getlineString;
			paired_ = true;
			messageQueue_.queueMessage(std::format("{} found previously pairedSwitchMac {}", printPrefix, pairedSwitchMac_));
		} else
		{
			messageQueue_.queueMessage(std::format("{} invalid MAC address read: {}", printPrefix, getlineString));
		}
	}

	xboxButtonHeldDownStart_ = std::chrono::high_resolution_clock::now();
	xboxButtonHeldDownStop_ = xboxButtonHeldDownStart_;

	threadsShouldRun_ = true;
	communicationThread_ = std::thread(&Controller::communicationLoop, this);
	controllerAndKeyboardInputThread_ = std::thread(&Controller::controllerAndKeyboardInputLoop, this);
}

Controller::~Controller()
{
	threadsShouldRun_ = false;
	communicationThread_.join();
	controllerAndKeyboardInputThread_.join();
	closeL2capFDsIfOpen();
	if(controllerType_ == ControllerType::ProController)
	{
		messageQueue_.queueMessage(std::format("{} ProController Destroyed!", printPrefix));
	} else if(controllerType_ == ControllerType::LeftJoycon)
	{
		messageQueue_.queueMessage(std::format("{} LeftJoycon Destroyed!", printPrefix));
	} else
	{
		messageQueue_.queueMessage(std::format("{} RightJoycon Destroyed!", printPrefix));
	}
}

void Controller::communicationLoop()
{
	const std::string printPrefix = "[communicationLoop]";

	bdaddr_t localMac = getLocalMac();
	char vibratorByte = getRandomVibratorNibble();

	unsigned char overflowClockTicks = 0;
	while(threadsShouldRun_)
	{
		std::chrono::time_point<std::chrono::high_resolution_clock> overflowClockStart = std::chrono::high_resolution_clock::now();
		std::chrono::time_point<std::chrono::high_resolution_clock> shouldSendMessageAtTimePoint = overflowClockStart + HzCurrentCommunicationRate_.load();

		if(PairButton_)
		{
			pairToSwitch();
		} else if(!connected_ && !connecting_ && paired_ && !pairing_)
		{
			if
			(
				(controllerType_ == ControllerType::ProController && A_) ||
				(controllerType_ == ControllerType::LeftJoycon && Down_) ||
				(controllerType_ == ControllerType::RightJoycon && X_)
			)
			{
				reconnectionAttempts_ = 0;
				connectToSwitch();
			}
		}

		if(!connected_)
		{
			std::this_thread::sleep_for(Hz15InMicroseconds_);
		} else
		{
			char interruptSocketReadBuf[64];
			char controlSocketReadBuf[64];
			std::memset(interruptSocketReadBuf, 0, sizeof(interruptSocketReadBuf));
			std::memset(controlSocketReadBuf, 0, sizeof(controlSocketReadBuf));

			pollfd pollFDs[2];
			int nPollFDs = 2;
			int pollTimeoutMilliseconds = 0;
			pollFDs[0].fd = l2capFDs_.interruptSocket;
			pollFDs[0].events = POLLIN;
			pollFDs[1].fd = l2capFDs_.controlSocket;
			pollFDs[1].events = POLLIN;

			int interruptSocketConnectionReadRet = -1;
			int controlSocketConnectionReadRet = -1;
			if(poll(pollFDs, nPollFDs, pollTimeoutMilliseconds) < 0)
			{
				perror("something went wrong while polling l2capFDs");
			} else
			{
				if(pollFDs[0].revents & POLLIN)
				{
					interruptSocketConnectionReadRet = read(l2capFDs_.interruptSocket, interruptSocketReadBuf, sizeof(interruptSocketReadBuf));
				}
				if(pollFDs[1].revents & POLLIN)
				{
					controlSocketConnectionReadRet = read(l2capFDs_.controlSocket, controlSocketReadBuf, sizeof(controlSocketReadBuf));
				}
			}

			if(interruptSocketConnectionReadRet == 0 || controlSocketConnectionReadRet == 0)
			{
				messageQueue_.queueMessage(std::format("{} EOF reached! closing l2cap sockets", printPrefix));
				closeL2capFDsIfOpen();
				connected_ = false;

				messageQueue_.queueMessage(std::format("{} attempting reconnection...", printPrefix));
				while(reconnectionAttempts_ < reconnectionAttemptsMax_ && threadsShouldRun_)
				{
					++reconnectionAttempts_;
					messageQueue_.queueMessage(std::format("{} reconnection attempt: {}", printPrefix, reconnectionAttempts_));
					if(connectToSwitch())
					{
						messageQueue_.queueMessage(std::format("{} reconnection attempts successful!", printPrefix));
						break;
					}
					std::this_thread::sleep_for(std::chrono::milliseconds(500));
				}
				if(reconnectionAttempts_ >= reconnectionAttemptsMax_)
				{
					messageQueue_.queueMessage(std::format("{} failed reconnection after {} attempts", printPrefix, reconnectionAttempts_));
					closeL2capFDsIfOpen();
					connected_ = false;
				}
			}

			char subcommandReplyBuf[36];
			std::memset(subcommandReplyBuf, 0, sizeof(subcommandReplyBuf));
			char receivedSubcommand = interruptSocketReadBuf[11];
			bool subcommandReceivedThisFrame = false;

			//parse outputReport
			if(interruptSocketConnectionReadRet >= 1)
			{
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
								messageQueue_.queueMessage(std::format("Subcommand::GetOnlyControllerState"));
								subcommandReplyBuf[0] = 0x80;
								subcommandReplyBuf[1] = 0x00;
								subcommandReplyBuf[2] = 0x03;
								break;
							}
							case Subcommand::BluetoothManualPairing:
							{
								messageQueue_.queueMessage(std::format("Subcommand::BluetoothManualPairing"));
								//char pairRequestType = interruptSocketReadBuf[2];
								//char receivedSubcommand = interruptSocketReadBuf[11];
								break;
							}
							case Subcommand::RequestDeviceInfo:
							{
								messageQueue_.queueMessage(std::format("Subcommand::RequestDeviceInfo"));
								HzCurrentCommunicationRate_ = Hz15InMicroseconds_;
								subcommandReplyBuf[0] = 0x82;
								subcommandReplyBuf[1] = (char)receivedSubcommand;
								subcommandReplyBuf[2] = 0x03; //firmware version
								subcommandReplyBuf[3] = 0x89; //0x8B; //firmware version
								subcommandReplyBuf[4] = (char)controllerType_;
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
								messageQueue_.queueMessage(std::format("Subcommand::SetInputReportMode"));
								inputReportMode_ = (InputReportMode)interruptSocketReadBuf[12];
								if(inputReportMode_ == InputReportMode::StandardFullMode)
								{
									/* overloads switch on 'change grip/order menu', so switch communication rate after reconnection? Friday, April 10, 2026, 13:11:04
									if(controllerType == ControllerType::ProController)
									{
										HzCurrentCommunicationRate = Hz120InMicroseconds;
									} else
									{
										HzCurrentCommunicationRate = Hz60InMicroseconds;
									}
									*/
									HzCurrentCommunicationRate_ = Hz60InMicroseconds_;
								} else if(inputReportMode_ == InputReportMode::Simple_HID_Mode)
								{
									HzCurrentCommunicationRate_ = Hz15InMicroseconds_;
								}
								subcommandReplyBuf[0] = 0x80; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;
								break;
							}
							case Subcommand::TriggerButtonsElapsedTime:
							{
								messageQueue_.queueMessage(std::format("Subcommand::TriggerButtonsElapsedTime"));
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
								messageQueue_.queueMessage(std::format("Subcommand::SetShipmentLowPowerState"));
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
								messageQueue_.queueMessage(std::format("Subcommand::SpiFlashRead"));
								uint32_t bigEndianSpiFlashReadMemoryAddress = 0;
								bigEndianSpiFlashReadMemoryAddress |= interruptSocketReadBuf[12];
								bigEndianSpiFlashReadMemoryAddress |= ((uint32_t)interruptSocketReadBuf[13] << 8);
								bigEndianSpiFlashReadMemoryAddress |= ((uint32_t)interruptSocketReadBuf[14] << 16);
								bigEndianSpiFlashReadMemoryAddress |= ((uint32_t)interruptSocketReadBuf[15] << 24);
								unsigned char lengthOfSpiFlashRead = interruptSocketReadBuf[16]; //max value of 0x1D
								messageQueue_.queueMessage(std::format("bigEndianSpiFlashReadMemoryAddress: {}", bigEndianSpiFlashReadMemoryAddress));
								messageQueue_.queueMessage(std::format("lengthOfSpiFlashRead: {}", lengthOfSpiFlashRead));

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
									subcommandReplyBuf[7] = bodyColor_.r;
									subcommandReplyBuf[8] = bodyColor_.g;
									subcommandReplyBuf[9] = bodyColor_.b;

									//buttons color RGB
									subcommandReplyBuf[10] = buttonsColor_.r;
									subcommandReplyBuf[11] = buttonsColor_.g;
									subcommandReplyBuf[12] = buttonsColor_.b;

									if(controllerType_ == ControllerType::ProController)
									{
										//left grip color RGB
										subcommandReplyBuf[13] = leftGripColor_.r;
										subcommandReplyBuf[14] = leftGripColor_.g;
										subcommandReplyBuf[15] = leftGripColor_.b;

										//right grip color RGB
										subcommandReplyBuf[16] = rightGripColor_.r;
										subcommandReplyBuf[17] = rightGripColor_.g;
										subcommandReplyBuf[18] = rightGripColor_.b;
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
									if(controllerType_ == ControllerType::ProController)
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
										if(controllerType_ == ControllerType::LeftJoycon)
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
									subcommandReplyBuf[16] = controllerType_ == ControllerType::ProController ? 0x96 : 0xAE;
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
									if(controllerType_ != ControllerType::RightJoycon)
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
									if(controllerType_ != ControllerType::LeftJoycon)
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
									subcommandReplyBuf[26] = bodyColor_.r;
									subcommandReplyBuf[27] = bodyColor_.g;
									subcommandReplyBuf[28] = bodyColor_.b;

									//buttons color RGB
									subcommandReplyBuf[29] = buttonsColor_.r;
									subcommandReplyBuf[30] = buttonsColor_.g;
									subcommandReplyBuf[31] = buttonsColor_.b;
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
								messageQueue_.queueMessage(std::format("Subcommand::Set_NFC_IR_MCU_Configuration"));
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
								messageQueue_.queueMessage(std::format("Subcommand::Set_NFC_IR_MCU_State"));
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
								messageQueue_.queueMessage(std::format("Subcommand::SetPlayerLights"));
								playerLightBitField_ = interruptSocketReadBuf[12];
								subcommandReplyBuf[0] = 0x80; //ack
								subcommandReplyBuf[1] = (char)receivedSubcommand;
								break;
							}
							case Subcommand::GetPlayerLights:
							{
								subcommandReplyBuf[0] = 0xB0;
								subcommandReplyBuf[1] = 0x31;
								subcommandReplyBuf[2] = playerLightBitField_;
								break;
							}
							case Subcommand::SetHomeLight:
							{
								break;
							}
							case Subcommand::EnableIMU:
							{
								messageQueue_.queueMessage(std::format("Subcommand::EnableIMU"));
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
								messageQueue_.queueMessage(std::format("Subcommand::EnableVibration"));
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
						messageQueue_.queueMessage(std::format("OutputReport::RumbleOnly"));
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
				inputReportMode_ == InputReportMode::StandardFullMode ||
				subcommandReceivedThisFrame
			)
			{
				inputReportBuf[1] = (char)InputReport::Standard;
				inputReportBuf[2] = (char)overflowClockTicks;
				inputReportBuf[3] = (char)((int)BatteryLevel::Full << 4);
				if(controllerType_ == ControllerType::ProController)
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
				double leftJoystickXRatio;
				double leftJoystickYRatio;
				if(controllerType_ == ControllerType::ProController)
				{
					leftJoystickXRatio = ((double)leftJoystickX_ / std::numeric_limits<int16_t>::max());
					leftJoystickYRatio = -1 * (double)leftJoystickY_ / std::numeric_limits<int16_t>::max(); //??? joycon inverts already inverted y axis...? Friday, April 10, 2026, 00:51:30
				} else if(controllerType_ == ControllerType::LeftJoycon)
				{
					leftJoystickXRatio = -1 * (double)leftJoystickY_ / std::numeric_limits<int16_t>::max();
					leftJoystickYRatio = -1 * ((double)leftJoystickX_ / std::numeric_limits<int16_t>::max());
				} else
				{
					//disable spoofed joycon's left joystick if is RightJoycon
					leftJoystickXRatio = 0;
					leftJoystickYRatio = 0;
				}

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
				double rightJoystickXRatio;
				double rightJoystickYRatio;
				if(controllerType_ == ControllerType::ProController)
				{
					rightJoystickXRatio = ((double)rightJoystickX_ / std::numeric_limits<int16_t>::max());
					rightJoystickYRatio = -1 * (double)rightJoystickY_ / std::numeric_limits<int16_t>::max();
				} else if(controllerType_ == ControllerType::RightJoycon)
				{
					//use xbox controller's left joystick, and translate to RightJoycon's right joystick,
					//since using xbox controller's right joystick for movement is annoying and doesn't really make sense
					rightJoystickXRatio = (double)leftJoystickY_ / std::numeric_limits<int16_t>::max();
					rightJoystickYRatio = ((double)leftJoystickX_ / std::numeric_limits<int16_t>::max());
				} else
				{
					//disable spoofed joycon's right joystick if is LeftJoycon
					rightJoystickXRatio = 0;
					rightJoystickYRatio = 0;
				}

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

				inputReportBuf[13] = vibratorByte;

				if(subcommandReceivedThisFrame)
				{
					for(size_t x = 0; x < sizeof(subcommandReplyBuf); ++x)
					{
						inputReportBuf[14 + x] = subcommandReplyBuf[x];
					}
				}
			} else if(inputReportMode_ == InputReportMode::Simple_HID_Mode)
			{
				inputReportBuf[1] = (char)InputReport::NormalController;

				//button status
				if(controllerType_ == ControllerType::LeftJoycon)
				{
					inputReportBuf[2] = Down_
						| (Right_ << 1)
						| (Left_ << 2)
						| (Up_ << 3)
						| (LeftSL_ << 4)
						| (LeftSR_ << 5);
				} else if(controllerType_ == ControllerType::RightJoycon)
				{
					inputReportBuf[2] = Down_
						| (Right_ << 1)
						| (Left_ << 2)
						| (Up_ << 3)
						| (RightSL_ << 4)
						| (RightSR_ << 5);
				} else
				{
					inputReportBuf[2] = Down_
						| (Right_ << 1)
						| (Left_ << 2)
						| (Up_ << 3)
						| (LeftSL_ << 4) | (LeftSR_ << 5)
						| (RightSL_ << 4) | (RightSR_ << 5);
				}
				inputReportBuf[3] = Minus_
					| (Plus_ << 1)
					| (LStick_ << 2)
					| (RStick_ << 3)
					| (Home_ << 4)
					| (Capture_ << 5)
					| (L_ << 6) | (R_ << 6)
					| (ZL_ << 7) | (ZR_ << 7);

				inputReportBuf[4] = (char)generateJoystickStickHatData();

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
				uint16_t leftJoystickXInJoyconFormat = leftJoystickX_ + std::numeric_limits<int16_t>::max();
				uint16_t leftJoystickYInJoyconFormat = leftJoystickY_ + std::numeric_limits<int16_t>::max();
				inputReportBuf[13] = (char)leftJoystickXInJoyconFormat;
				inputReportBuf[14] = (char)(leftJoystickXInJoyconFormat >> 8);
				inputReportBuf[15] = (char)leftJoystickYInJoyconFormat;
				inputReportBuf[16] = (char)(leftJoystickYInJoyconFormat >> 8);

				//right analog stick data
				uint16_t rightJoystickXInJoyconFormat = rightJoystickX_ + std::numeric_limits<int16_t>::max();
				uint16_t rightJoystickYInJoyconFormat = rightJoystickY_ + std::numeric_limits<int16_t>::max();
				inputReportBuf[17] = (char)rightJoystickXInJoyconFormat;
				inputReportBuf[18] = (char)(rightJoystickXInJoyconFormat >> 8);
				inputReportBuf[19] = (char)rightJoystickYInJoyconFormat;
				inputReportBuf[20] = (char)(rightJoystickYInJoyconFormat >> 8);
			}

			if
			(
				inputReportMode_ == InputReportMode::StandardFullMode ||
				subcommandReceivedThisFrame ||
				(
					inputReportMode_ == InputReportMode::Simple_HID_Mode &&
					buttonsUpdated()
				)
			)
			{
				std::this_thread::sleep_until(shouldSendMessageAtTimePoint);
				write(l2capFDs_.interruptSocket, inputReportBuf, sizeof(inputReportBuf));
			} else
			{
				std::this_thread::sleep_until(shouldSendMessageAtTimePoint);
			}
		}

		std::chrono::time_point<std::chrono::high_resolution_clock> overflowClockEnd = std::chrono::high_resolution_clock::now();
		overflowClockTicks += std::chrono::duration_cast<std::chrono::microseconds>(overflowClockEnd - overflowClockStart) / joyconTimerTickRateMicroseconds_;
	}
}

void Controller::controllerAndKeyboardInputLoop()
{
	const std::string printPrefix = "[controllerAndKeyboardInputLoop]";

	if(!SDL_Init(SDL_INIT_GAMEPAD))
	{
		messageQueue_.queueMessage(std::format("{} failed to initialize SDL: {}", printPrefix, SDL_GetError()));
		SDL_Quit();
		return;
	}

	if(!SDL_HasGamepad())
	{
		messageQueue_.queueMessage(std::format("{} no controller connected", printPrefix));
		messageQueue_.queueMessage(std::format("{} waiting for controller to be plugged in...", printPrefix));
	}
	SDL_Gamepad* gamepad = NULL;
	while(threadsShouldRun_)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(10));

		SDL_Event event;
		while(SDL_PollEvent(&event))
		{
			switch(event.type)
			{
				case SDL_EVENT_GAMEPAD_ADDED:
				{
					int gamepadCount;
					SDL_JoystickID* gamepadIDs = SDL_GetGamepads(&gamepadCount);
					if(gamepadIDs[0] != 0)
					{
						gamepad = SDL_OpenGamepad(gamepadIDs[0]);
						messageQueue_.queueMessage(std::format("{} controller connected: {}", printPrefix, SDL_GetGamepadName(gamepad)));
					} else
					{
						messageQueue_.queueMessage(std::format("{} failed to open controller", printPrefix));
					}
					SDL_free(gamepadIDs);
					break;
				}
				case SDL_EVENT_GAMEPAD_REMOVED:
				{
					messageQueue_.queueMessage(std::format("{} controller disconnected: {}", printPrefix, SDL_GetGamepadName(gamepad)));
					SDL_CloseGamepad(gamepad);
					break;
				}

				case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
				{
					switch(event.gbutton.button)
					{
						case SDL_GAMEPAD_BUTTON_EAST:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								A_ = true;
							} else if (controllerType_ == ControllerType::LeftJoycon)
							{
								//don't forget that joycons are sideways
								Down_ = true;
							} else
							{
								X_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_SOUTH:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								B_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Left_ = true;
							} else
							{
								A_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_NORTH:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								X_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Right_ = true;
							} else
							{
								Y_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_WEST:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Y_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Up_ = true;
							} else
							{
								B_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								L_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								LeftSL_ = true;
							} else
							{
								RightSL_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								R_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								LeftSR_ = true;
							} else
							{
								RightSR_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Right_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Down_ = true;
							} else
							{
								X_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Down_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Left_ = true;
							} else
							{
								A_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_UP:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Up_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Right_ = true;
							} else
							{
								X_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Left_ = true;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Up_ = true;
							} else
							{
								B_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_LEFT_STICK:
							LStick_ = true;
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
							RStick_ = true;
						break;
						case SDL_GAMEPAD_BUTTON_BACK:
						{
							//GameSir G7 SE, double square button on left of xbox button, treat as joycon capture button
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_)
							{
								Minus_ = true;
								Capture_ = false;
							} else
							{
								Capture_ = true;
								Minus_ = false;
							}
							break;
						}
						//GameSir G7 SE, xbox button
						case SDL_GAMEPAD_BUTTON_GUIDE:
						{
							xboxButtonHeldDownStart_ = std::chrono::high_resolution_clock::now();
							xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_ = !xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_;
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_)
							{
								messageQueue_.queueMessage(std::format("plus, minus, toggled on"));
							} else
							{
								messageQueue_.queueMessage(std::format("home, capture, toggled on"));
							}
							break;
						}
						//GameSir G7 SE, triple line hamburger button, on right of xbox button, treat as joycon home button
						case SDL_GAMEPAD_BUTTON_START:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_)
							{
								Plus_ = true;
								Home_ = false;
							} else
							{
								Home_ = true;
								Plus_ = false;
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
							if(controllerType_ == ControllerType::ProController)
							{
								A_ = false;
							} else if (controllerType_ == ControllerType::LeftJoycon)
							{
								Down_ = false;
							} else
							{
								X_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_SOUTH:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								B_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Left_ = false;
							} else
							{
								A_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_NORTH:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								X_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Right_ = false;
							} else
							{
								Y_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_WEST:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Y_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Up_ = false;
							} else
							{
								B_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								L_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								LeftSL_ = false;
							} else
							{
								RightSL_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								R_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								LeftSR_ = false;
							} else
							{
								RightSR_ = false;
							}
							break;
						}
						break;
						case SDL_GAMEPAD_BUTTON_DPAD_RIGHT:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Right_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Down_ = false;
							} else
							{
								X_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_DOWN:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Down_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Left_ = false;
							} else
							{
								A_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_UP:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Up_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Right_ = false;
							} else
							{
								X_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_DPAD_LEFT:
						{
							if(controllerType_ == ControllerType::ProController)
							{
								Left_ = false;
							} else if(controllerType_ == ControllerType::LeftJoycon)
							{
								Up_ = false;
							} else
							{
								B_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_LEFT_STICK:
							LStick_ = false;
						break;
						case SDL_GAMEPAD_BUTTON_RIGHT_STICK:
							RStick_ = false;
						break;
						case SDL_GAMEPAD_BUTTON_BACK:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_)
							{
								Minus_ = false;
							} else
							{
								Capture_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_GUIDE:
						{
							xboxButtonHeldDownStop_ = std::chrono::high_resolution_clock::now();
							std::chrono::duration<double> xboxButtonHeldDownDuration = xboxButtonHeldDownStop_ - xboxButtonHeldDownStart_;
							if(xboxButtonHeldDownDuration >= std::chrono::seconds(1))
							{
								messageQueue_.queueMessage(std::format("PairButton pressed"));
								PairButton_ = true;
							}
							break;
						}
						case SDL_GAMEPAD_BUTTON_START:
						{
							if(xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_)
							{
								Plus_ = false;
							} else
							{
								Home_ = false;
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
						case SDL_GAMEPAD_AXIS_LEFTX:
						{
							if(abs(event.gaxis.value) > joystickDeadZone_)
							{
								leftJoystickX_ = event.gaxis.value;
							} else
							{
								leftJoystickX_ = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFTY:
						{
							if(abs(event.gaxis.value) > joystickDeadZone_)
							{
								leftJoystickY_ = event.gaxis.value;
							} else
							{
								leftJoystickY_ = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTX:
						{
							if(abs(event.gaxis.value) > joystickDeadZone_)
							{
								rightJoystickX_ = event.gaxis.value;
							} else
							{
								rightJoystickX_ = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHTY:
						{
							if(abs(event.gaxis.value) > joystickDeadZone_)
							{
								rightJoystickY_ = event.gaxis.value;
							} else
							{
								rightJoystickY_ = 0;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_LEFT_TRIGGER:
						{
							if(event.gaxis.value > axisDeadZone_)
							{
								ZL_ = true;
							} else
							{
								ZL_ = false;
							}
							break;
						}
						case SDL_GAMEPAD_AXIS_RIGHT_TRIGGER:
						{
							if(event.gaxis.value > axisDeadZone_)
							{
								ZR_ = true;
							} else
							{
								ZR_ = false;
							}
							break;
						}
					}
					break;
				}
			}

		}

		if(keyboardEnabled_)
		{
			KeyboardInput& keyboardInput = KeyboardInput::getInstance();
			if(keyboardInput.getKeyState(KeyboardInputKey::W))
			{
				if
				(
					controllerType_ == ControllerType::ProController &&
					(
						keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
						keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
					)
				)
				{
					Up_ = true;
				} else
				{
					leftJoystickY_ = std::numeric_limits<int16_t>::min();
				}
			} else
			{
				Up_ = false;
				leftJoystickY_ = 0;
			}
			if(keyboardInput.getKeyState(KeyboardInputKey::S))
			{
				if
				(
					controllerType_ == ControllerType::ProController &&
					(
						keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
						keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
					)
				)
				{
					Down_ = true;
				} else
				{
					leftJoystickY_ = std::numeric_limits<int16_t>::max();
				}
			} else
			{
				Down_ = false;
				if(!keyboardInput.getKeyState(KeyboardInputKey::W))
				{
					leftJoystickY_ = 0;
				}
			}
			if(keyboardInput.getKeyState(KeyboardInputKey::A))
			{
				if
				(
					controllerType_ == ControllerType::ProController &&
					(
						keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
						keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
					)
				)
				{
					Left_ = true;
				} else
				{
					leftJoystickX_ = std::numeric_limits<int16_t>::min();
				}
			} else
			{
				Left_ = false;
				leftJoystickX_ = 0;
			}
			if(keyboardInput.getKeyState(KeyboardInputKey::D))
			{
				if
				(
					controllerType_ == ControllerType::ProController &&
					(
						keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
						keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
					)
				)
				{
					Right_ = true;
				} else
				{
					leftJoystickX_ = std::numeric_limits<int16_t>::max();
				}
			} else
			{
				Right_ = false;
				if(!keyboardInput.getKeyState(KeyboardInputKey::A))
				{
					leftJoystickX_ = 0;
				}
			}

			if(controllerType_ == ControllerType::ProController)
			{
				if(keyboardInput.getKeyState(KeyboardInputKey::I))
				{
					rightJoystickY_ = std::numeric_limits<int16_t>::min();
				} else
				{
					rightJoystickY_ = 0;
				}
				if(keyboardInput.getKeyState(KeyboardInputKey::K))
				{
					rightJoystickY_ = std::numeric_limits<int16_t>::max();
				} else if(!keyboardInput.getKeyState(KeyboardInputKey::I))
				{
					rightJoystickY_ = 0;
				}
				if(keyboardInput.getKeyState(KeyboardInputKey::J))
				{
					rightJoystickX_ = std::numeric_limits<int16_t>::min();
				} else
				{
					rightJoystickX_ = 0;
				}
				if(keyboardInput.getKeyState(KeyboardInputKey::L))
				{
					rightJoystickX_ = std::numeric_limits<int16_t>::max();
				} else if(!keyboardInput.getKeyState(KeyboardInputKey::J))
				{
					rightJoystickX_ = 0;
				}
			}

			if(keyboardInput.getKeyState(KeyboardInputKey::Q))
			{
				if(controllerType_ == ControllerType::ProController)
				{
					if
					(
						keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
						keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
					)
					{
						ZL_ = true;
					} else
					{
						L_ = true;
					}
				} else if(controllerType_ == ControllerType::LeftJoycon)
				{
					LeftSL_ = true;
				} else
				{
					RightSL_ = true;
				}
			} else
			{
				L_ = false;
				ZL_ = false;
				LeftSL_ = false;
				RightSL_ = false;
			}

			if(keyboardInput.getKeyState(KeyboardInputKey::E))
			{
				if(controllerType_ == ControllerType::ProController)
				{
					if
					(
						keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
						keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
					)
					{
						ZR_ = true;
					} else
					{
						R_ = true;
					}
				} else if(controllerType_ == ControllerType::LeftJoycon)
				{
					LeftSR_ = true;
				} else
				{
					RightSR_ = true;
				}
			} else
			{
				R_ = false;
				ZR_ = false;
				LeftSR_ = false;
				RightSR_ = false;
			}

			bool east = keyboardInput.getKeyState(KeyboardInputKey::APOSTROPHE);
			if(controllerType_ == ControllerType::ProController)
			{
				A_ = east;
			} else if (controllerType_ == ControllerType::LeftJoycon)
			{
				Down_ = east;
			} else
			{
				X_ = east;
			}

			bool south = keyboardInput.getKeyState(KeyboardInputKey::SEMICOLON);
			if(controllerType_ == ControllerType::ProController)
			{
				B_ = south;
			} else if(controllerType_ == ControllerType::LeftJoycon)
			{
				Left_ = south;
			} else
			{
				A_ = south;
			}

			bool north = keyboardInput.getKeyState(KeyboardInputKey::LEFTBRACE);
			if(controllerType_ == ControllerType::ProController)
			{
				X_ = north;
			} else if(controllerType_ == ControllerType::LeftJoycon)
			{
				Right_ = north;
			} else
			{
				Y_ = north;
			}

			bool west = keyboardInput.getKeyState(KeyboardInputKey::P);
			if(controllerType_ == ControllerType::ProController)
			{
				Y_ = west;
			} else if(controllerType_ == ControllerType::LeftJoycon)
			{
				Up_ = west;
			} else
			{
				B_ = west;
			}

			if
			(
				keyboardInput.getKeyState(KeyboardInputKey::MINUS) &&
				(
					controllerType_ == ControllerType::ProController ||
					controllerType_ == ControllerType::LeftJoycon
				)
			)
			{
				if
				(
					keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
					keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
				)
				{
					Capture_ = true;
				} else
				{
					Minus_ = true;
				}
			} else
			{
				Capture_ = false;
				Minus_ = false;
			}

			if
			(
				keyboardInput.getKeyState(KeyboardInputKey::EQUAL) &&
				(
					controllerType_ == ControllerType::ProController ||
					controllerType_ == ControllerType::RightJoycon
				)
			)
			{
				if
				(
					keyboardInput.getKeyState(KeyboardInputKey::LEFTSHIFT) ||
					keyboardInput.getKeyState(KeyboardInputKey::RIGHTSHIFT)
				)
				{
					Home_ = true;
				} else
				{
					Plus_ = true;
				}
			} else
			{
				Home_ = false;
				Plus_ = false;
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
	threadsShouldRun_ = false;
}

bool Controller::isConnecting() const
{
	return connecting_;
}

bool Controller::isConnected() const
{
	return connected_;
}

bool Controller::isPairing() const
{
	return pairing_;
}

bool Controller::isPaired() const
{
	return paired_;
}

std::chrono::microseconds Controller::getHzCurrentCommunicationRate() const
{
	return HzCurrentCommunicationRate_;
}

ControllerType Controller::getControllerType() const
{
	return controllerType_;
}

unsigned char Controller::getPlayerLightBitField() const
{
	return playerLightBitField_;
}

ControllerButtonJoystickStates Controller::getControllerButtonJoystickStates() const
{
	ControllerButtonJoystickStates controllerButtonAndJoystickStates;
	//right
	controllerButtonAndJoystickStates.Y = Y_;
	controllerButtonAndJoystickStates.X = X_;
	controllerButtonAndJoystickStates.B = B_;
	controllerButtonAndJoystickStates.A = A_;
	controllerButtonAndJoystickStates.RightSR = RightSR_;
	controllerButtonAndJoystickStates.RightSL = RightSL_;
	controllerButtonAndJoystickStates.R = R_;
	controllerButtonAndJoystickStates.ZR = ZR_;

	//shared
	controllerButtonAndJoystickStates.Minus = Minus_;
	controllerButtonAndJoystickStates.Plus = Plus_;
	controllerButtonAndJoystickStates.RStick = RStick_;
	controllerButtonAndJoystickStates.LStick = LStick_;
	controllerButtonAndJoystickStates.Home = Home_;
	controllerButtonAndJoystickStates.Capture = Capture_;
	controllerButtonAndJoystickStates.ChargingGrip = ChargingGrip_;

	controllerButtonAndJoystickStates.PairButton = PairButton_;

	//left
	controllerButtonAndJoystickStates.Down = Down_;
	controllerButtonAndJoystickStates.Up = Up_;
	controllerButtonAndJoystickStates.Right = Right_;
	controllerButtonAndJoystickStates.Left = Left_;
	controllerButtonAndJoystickStates.LeftSR = LeftSR_;
	controllerButtonAndJoystickStates.LeftSL = LeftSL_;
	controllerButtonAndJoystickStates.L = L_;
	controllerButtonAndJoystickStates.ZL = ZL_;

	//joysticks
	controllerButtonAndJoystickStates.leftJoystickHatData = generateJoystickStickHatData();
	controllerButtonAndJoystickStates.rightJoystickHatData = generateJoystickStickHatData(false);

	//xbox toggle
	controllerButtonAndJoystickStates.xboxButtonToggleShowPlusMinusOtherwiseHomeCapture = xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_;

	return controllerButtonAndJoystickStates;
}

bool Controller::buttonsUpdated() const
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

	//xbox toggle
	static bool prevState_xboxButtonToggleShowPlusMinusOtherwiseHomeCapture = true;

	if
	(
		//right
		prevState_Y != Y_ ||
		prevState_X != X_ ||
		prevState_B != B_ ||
		prevState_A != A_ ||
		prevState_RightSR != RightSR_ ||
		prevState_RightSL != RightSL_ ||
		prevState_R != R_ ||
		prevState_ZR != ZR_ ||

		//shared
		prevState_Minus != Minus_ ||
		prevState_Plus != Plus_ ||
		prevState_RStick != RStick_ ||
		prevState_LStick != LStick_ ||
		prevState_Home != Home_ ||
		prevState_Capture != Capture_ ||
		prevState_ChargingGrip != ChargingGrip_ ||

		//left
		prevState_Down != Down_ ||
		prevState_Up != Up_ ||
		prevState_Right != Right_ ||
		prevState_Left != Left_ ||
		prevState_LeftSR != LeftSR_ ||
		prevState_LeftSL != LeftSL_ ||
		prevState_L != L_ ||
		prevState_ZL != ZL_ ||

		//xbox toggle
		prevState_xboxButtonToggleShowPlusMinusOtherwiseHomeCapture != xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_
	)
	{
		//right
		prevState_Y = Y_;
		prevState_X = X_;
		prevState_B = B_;
		prevState_A = A_;
		prevState_RightSR = RightSR_;
		prevState_RightSL = RightSL_;
		prevState_R = R_;
		prevState_ZR = ZR_;

		//shared
		prevState_Minus = Minus_;
		prevState_Plus = Plus_;
		prevState_RStick = RStick_;
		prevState_LStick = LStick_;
		prevState_Home = Home_;
		prevState_Capture = Capture_;
		prevState_ChargingGrip = ChargingGrip_;

		//left
		prevState_Down = Down_;
		prevState_Up = Up_;
		prevState_Right = Right_;
		prevState_Left = Left_;
		prevState_LeftSR = LeftSR_;
		prevState_LeftSL = LeftSL_;
		prevState_L = L_;
		prevState_ZL = ZL_;

		//xbox toggle
		prevState_xboxButtonToggleShowPlusMinusOtherwiseHomeCapture = xboxButtonToggleShowPlusMinusOtherwiseHomeCapture_;

		return true;
	}
	return false;
}

bool Controller::sticksUpdated() const
{
	static int16_t prevLeftJoystickX = 0;
	static int16_t prevLeftJoystickY = 0;
	static int16_t prevRightJoystickX = 0;
	static int16_t prevRightJoystickY = 0;

	if
	(
		prevLeftJoystickX != leftJoystickX_ ||
		prevLeftJoystickY != leftJoystickY_ ||
		prevRightJoystickX != rightJoystickX_ ||
		prevRightJoystickY != rightJoystickY_
	)
	{
		prevLeftJoystickX = leftJoystickX_;
		prevLeftJoystickY = leftJoystickY_;
		prevRightJoystickX = rightJoystickX_;
		prevRightJoystickY = rightJoystickY_;
		return true;
	}
	return false;
}

bool Controller::isKeyboardEnabled() const
{
	return keyboardEnabled_;
}

void Controller::setKeyboardEnabled(bool enabled)
{
	keyboardEnabled_ = enabled;
}

Color Controller::getBodyColor() const
{
	return bodyColor_;
}

Color Controller::getButtonsColor() const
{
	return buttonsColor_;
}

Color Controller::getLeftGripColor() const
{
	return leftGripColor_;
}

Color Controller::getRightGripColor() const
{
	return rightGripColor_;
}

void Controller::setBodyColor(Color color)
{
	bodyColor_ = color;
}

void Controller::setButtonsColor(Color color)
{
	buttonsColor_ = color;
}

void Controller::setLeftGripColor(Color color)
{
	leftGripColor_ = color;
}

void Controller::setRightGripColor(Color color)
{
	rightGripColor_ = color;
}

bool Controller::connectToSwitch()
{
	//HzCurrentCommunicationRate = Hz60InMicroseconds; //should be fine...?
	//inputReportMode = InputReportMode::StandardFullMode;
	HzCurrentCommunicationRate_ = Hz15InMicroseconds_;
	inputReportMode_ = InputReportMode::Simple_HID_Mode;
	connecting_ = true;

	messageQueue_.queueMessage(std::format("{} connecting...", printPrefix));
	messageQueue_.queueMessage(std::format("{} l2capTimeoutSeconds: {}", printPrefix, l2capTimeoutSeconds_));
	messageQueue_.queueMessage(std::format("{} l2capTimeoutMicroseconds: {}", printPrefix, l2capTimeoutMicroseconds_));
	std::future<L2capFileDescriptors> futureL2CapFDs = std::async
	(
		connectL2capSockets,
		l2capTimeoutSeconds_,
		l2capTimeoutMicroseconds_,
		pairedSwitchMac_.c_str()
	);
	std::this_thread::sleep_for(std::chrono::milliseconds(200)); //idk. Weird race condition where l2cap sockets need to be open before discoverable and pairable, Tuesday, March 24, 2026, 00:10:29

	//discoverable and pairable dbus calls reset class of device for some reason, as of Monday, March 23, 2026, 23:53:58
	bluezDbus_->setDiscoverable(true);
	if(pairing_)
	{
		bluezDbus_->setPairable(true);
	}

	std::this_thread::sleep_for(std::chrono::milliseconds(200)); //hack. Wait, otherwise other dbus calls reset device class for some reason
	if(bluezDbus_->setBluetoothClassOfDeviceToGamepadJoystick())
	{
		messageQueue_.queueMessage(std::format("{} bluetooth device class change to Gamepad/Joystick", printPrefix));
	} else
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth device class change to Gamepad/Joystick", printPrefix));
	}

	l2capFDs_ = futureL2CapFDs.get();
	if
	(
		l2capFDs_.controlSocket == -1 ||
		l2capFDs_.interruptSocket == -1
	)
	{
		connecting_ = false;
		messageQueue_.queueMessage(std::format("{} timed-out while trying to connect to switch", printPrefix));
		return false;
	}
	bluezDbus_->setPairable(false);
	bluezDbus_->setDiscoverable(false);
	connecting_ = false;
	connected_ = true;

	messageQueue_.queueMessage(std::format("{} connected to switch", printPrefix));
	return true;
}

bool Controller::pairToSwitch()
{
	reconnectionAttempts_ = 0;
	HzCurrentCommunicationRate_ = Hz15InMicroseconds_; //can only pair on "Change Grip/Order" menu, so this should be fine Friday, April 10, 2026, 13:40:24
	inputReportMode_ = InputReportMode::Simple_HID_Mode;
	PairButton_ = false;

	bluezDbus_->removeAllSavedDevices();
	closeL2capFDsIfOpen();

	std::fstream write;
	write.open(bluezDbus_->getSavedPairedSwitchMacFilePath(), std::fstream::out | std::fstream::trunc);
	if(write.fail())
	{
		messageQueue_.queueMessage(std::format("{} failed to clean file {}", printPrefix, bluezDbus_->getSavedPairedSwitchMacFilePath()));
	}
	pairedSwitchMac_ = "";

	connected_ = false;
	connecting_ = false;
	paired_ = false;
	pairing_ = true;

	messageQueue_.queueMessage(std::format("{} pairing...", printPrefix));
	messageQueue_.queueMessage(std::format("{} l2capTimeoutSeconds: {}", printPrefix, l2capTimeoutSeconds_));
	messageQueue_.queueMessage(std::format("{} l2capTimeoutMicroseconds: {}", printPrefix, l2capTimeoutMicroseconds_));
	std::future<L2capFileDescriptors> futureL2CapFDs = std::async
	(
		acceptL2capSockets,
		l2capTimeoutSeconds_,
		l2capTimeoutMicroseconds_
	);
	std::this_thread::sleep_for(std::chrono::milliseconds(200));

	bluezDbus_->setDiscoverable(true);
	if(pairing_)
	{
		bluezDbus_->setPairable(true);
	}

	std::this_thread::sleep_for(std::chrono::milliseconds(200));
	if(bluezDbus_->setBluetoothClassOfDeviceToGamepadJoystick())
	{
		messageQueue_.queueMessage(std::format("{} bluetooth device class change to Gamepad/Joystick", printPrefix));
	} else
	{
		messageQueue_.queueMessage(std::format("{} failed to bluetooth device class change to Gamepad/Joystick", printPrefix));
	}

	l2capFDs_ = futureL2CapFDs.get();
	if
	(
		l2capFDs_.controlSocket == -1 ||
		l2capFDs_.interruptSocket == -1
	)
	{
		pairing_ = false;
		messageQueue_.queueMessage(std::format("{} timed-out while trying to pair to switch", printPrefix));
		return false;
	} else
	{
		pairedSwitchMac_ = bluezDbus_->getTrustAndSaveConnectedDeviceMac();
		messageQueue_.queueMessage(std::format("{} trusted device {}", printPrefix, pairedSwitchMac_));
	}
	bluezDbus_->setPairable(false);
	bluezDbus_->setDiscoverable(false);
	pairing_ = false;
	paired_ = true;
	connected_ = true;

	messageQueue_.queueMessage(std::format("{} paired to switch", printPrefix));
	return true;
}

char Controller::generateButtonStatusRight() const
{
	return Y_
	| (X_ << 1)
	| (B_ << 2)
	| (A_ << 3)
	| (RightSR_ << 4)
	| (RightSL_ << 5)
	| (R_ << 6)
	| (ZR_ << 7);
}

char Controller::generateButtonStatusShared() const
{
	return Minus_
	| (Plus_ << 1)
	| (RStick_ << 2)
	| (LStick_ << 3)
	| (Home_ << 4)
	| (Capture_ << 5)
	| (ChargingGrip_ << 6);
}

char Controller::generateButtonStatusLeft() const
{
	return Down_
	| (Up_ << 1)
	| (Right_ << 2)
	| (Left_ << 3)
	| (LeftSR_ << 4)
	| (LeftSL_ << 5)
	| (L_ << 6)
	| (ZL_ << 7);
}

char Controller::getRandomVibratorNibble() const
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

StickHatData Controller::generateJoystickStickHatData(bool leftJoystick) const
{
	const int16_t targetJoystickX = leftJoystick ? leftJoystickX_ : rightJoystickX_;
	const int16_t targetJoystickY = leftJoystick ? leftJoystickY_ : rightJoystickY_;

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
	if(abs(targetJoystickX) <= joystickDeadZone_ && abs(targetJoystickY) <= joystickDeadZone_)
	{
		return StickHatData::Neutral;
	} else if(abs(targetJoystickY) >= 2 * abs(targetJoystickX))
	{
		if(targetJoystickY < 0)
		{
			return StickHatData::Up;
		} else
		{
			return StickHatData::Down;
		}
	} else if
	(
		abs(targetJoystickY) < 2 * abs(targetJoystickX) &&
		abs(targetJoystickY) > 0.5 * abs(targetJoystickX)
	)
	{
		if(targetJoystickX > 0 && targetJoystickY > 0)
		{
			return StickHatData::DownRight;
		} else if(targetJoystickX < 0 && targetJoystickY > 0)
		{
			return StickHatData::DownLeft;
		} else if(targetJoystickX < 0 && targetJoystickY < 0)
		{
			return StickHatData::UpLeft;
		} else if(targetJoystickX > 0 && targetJoystickY < 0)
		{
			return StickHatData::UpRight;
		}
	} else if(abs(targetJoystickY) <= 0.5 * abs(targetJoystickX))
	{
		if(targetJoystickX < 0)
		{
			return StickHatData::Left;
		} else
		{
			return StickHatData::Right;
		}
	}

	//should be unreachable but whatever
	return StickHatData::Neutral;
}

void Controller::closeL2capFDsIfOpen()
{
	if(l2capFDs_.controlSocket >= 0)
	{
		close(l2capFDs_.controlSocket);
	}
	if(l2capFDs_.interruptSocket >= 0)
	{
		close(l2capFDs_.interruptSocket);
	}
	l2capFDs_.controlSocket = -1;
	l2capFDs_.interruptSocket = -1;
}

std::array<int, 6> Controller::getBigEndianPairedSwitchMac()
{
	std::array<int, 6> empty = { 0, 0, 0, 0, 0, 0 };
	if(pairedSwitchMac_.empty())
	{
		return empty;
	}

	std::array<int, 6> returnArray;
	std::stringstream pairedSwitchMacStringStream(pairedSwitchMac_);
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
