#include <cctype>
#include <clocale>
#include <print>
#include <cstdlib>
#include <string>
#include <filesystem>
#include <fstream>

#include <cursesw.h>
#include <curses.h>

#include "MessageQueue.hpp"
#include "Controller.hpp"

#define bodyColorId 21
#define bodyColorRId 22
#define bodyColorGId 23
#define bodyColorBId 24
#define buttonsColorId 25
#define buttonsColorRId 26
#define buttonsColorGId 27
#define buttonsColorBId 28
#define leftGripColorId 29
#define leftGripColorRId 30
#define leftGripColorGId 31
#define leftGripColorBId 32
#define rightGripColorId 33
#define rightGripColorRId 34
#define rightGripColorGId 35
#define rightGripColorBId 36
#define playerLightColorId 37

#define bodyColorPairId 1
#define bodyColorPairRId 2
#define bodyColorPairGId 3
#define bodyColorPairBId 4
#define buttonsColorPairId 5
#define buttonsColorPairRId 6
#define buttonsColorPairGId 7
#define buttonsColorPairBId 8
#define leftGripColorPairId 9
#define leftGripColorPairRId 10
#define leftGripColorPairGId 11
#define leftGripColorPairBId 12
#define rightGripColorPairId 13
#define rightGripColorPairRId 14
#define rightGripColorPairGId 15
#define rightGripColorPairBId 16
#define playerLightColorPairId 17

std::wstring generatePlayerLightsAsciiArt(unsigned char playerLight)
{
	static bool flashStatus = false;
	const wchar_t on = L'■';
	wchar_t flash = (flashStatus = !flashStatus) ? L'■' : L'□';

	std::wstring lights = L"□ □ □ □";
	if(playerLight & 0b00000001)
	{
		lights.at(0 * 2) = on;
	}
	if(playerLight & 0b00000010)
	{
		lights.at(1 * 2) = on;
	}
	if(playerLight & 0b00000100)
	{
		lights.at(2 * 2) = on;
	}
	if(playerLight & 0b00001000)
	{
		lights.at(3 * 2) = on;
	}
	if(playerLight & 0b00010000)
	{
		lights.at(0 * 2) = flash;
	}
	if(playerLight & 0b00100000)
	{
		lights.at(1 * 2) = flash;
	}
	if(playerLight & 0b01000000)
	{
		lights.at(2 * 2) = flash;
	}
	if(playerLight & 0b10000000)
	{
		lights.at(3 * 2) = flash;
	}

	return lights;
}

std::array<std::wstring, 3> generateJoystickHatAsciiArt(StickHatData stickHatData, bool joystickPressed)
{
	std::array<std::wstring, 3> joystickHatAsciiData =
	{
		L"╭───╮",
		L"│   │",
		L"╰───╯"
	};

	wchar_t joystickHatWChar;
	if(joystickPressed)
	{
		joystickHatWChar = L'●';
	} else
	{
		joystickHatWChar = L'○';
	}

	switch(stickHatData)
	{
			case StickHatData::Up:
				joystickHatAsciiData.at(0).at(2) = joystickHatWChar;
			break;
			case StickHatData::UpRight:
				joystickHatAsciiData.at(0).at(4) = joystickHatWChar;
			break;
			case StickHatData::Right:
				joystickHatAsciiData.at(1).at(4) = joystickHatWChar;
			break;
			case StickHatData::DownRight:
				joystickHatAsciiData.at(2).at(4) = joystickHatWChar;
			break;
			case StickHatData::Down:
				joystickHatAsciiData.at(2).at(2) = joystickHatWChar;
			break;
			case StickHatData::DownLeft:
				joystickHatAsciiData.at(2).at(0) = joystickHatWChar;
			break;
			case StickHatData::Left:
				joystickHatAsciiData.at(1).at(0) = joystickHatWChar;
			break;
			case StickHatData::UpLeft:
				joystickHatAsciiData.at(0).at(0) = joystickHatWChar;
			break;
			case StickHatData::Neutral:
				joystickHatAsciiData.at(1).at(2) = joystickHatWChar;
			break;
	}
	return joystickHatAsciiData;
}

int printControllerAsciiArt(const Controller& controller, WINDOW* window, unsigned int startY, unsigned int startX)
{
	ControllerType controllerType = controller.getControllerType();
	ControllerButtonJoystickStates bs = controller.getControllerButtonJoystickStates();

	const std::array<std::wstring, 3> leftJoystickHatAsciiArt = generateJoystickHatAsciiArt(bs.leftJoystickHatData, bs.LStick);
	const std::array<std::wstring, 3> rightJoystickHatAsciiArt = generateJoystickHatAsciiArt(bs.rightJoystickHatData, bs.RStick);
	std::array<std::wstring, 11> controllerAsciiArt;
	std::pair<unsigned int, unsigned int> controllerPlayerLightsAsciiCoords;
	std::vector<std::pair<unsigned int, unsigned int>> controllerButtonAsciiCoords;
	std::vector<std::pair<unsigned int, unsigned int>> controllerLeftGripAsciiCoords;
	std::vector<std::pair<unsigned int, unsigned int>> controllerRightGripAsciiCoords;
	if(controllerType == ControllerType::ProController)
	{
		controllerButtonAsciiCoords =
		{
			//in (y, x) form because of ncurses
			//holy crap this is ugly
			//what am I doing what am I doing what am I doing
			//fix this later. Come up with more elegant solution, Tuesday, April 14, 2026, 20:15:50
			{0, 8}, {0, 9}, {0, 10}, {0, 11}, {0, 12}, {0, 13}, {0, 14}, {0, 30}, {0, 31}, {0, 32}, {0, 33}, {0, 34}, {0, 35}, {0, 36},
			{1, 7}, {1, 37},
			{2, 6}, {2, 9}, {2, 10}, {2, 11}, {2, 12}, {2, 13}, {2, 16}, {2, 29}, {2, 34}, {2, 38},
			{3, 9}, {3, 10}, {3, 11}, {3, 12}, {3, 13}, {3, 18}, {3, 27}, {3, 32}, {3, 36},
			{4, 9}, {4, 10}, {4, 11}, {4, 12}, {4, 13}, {4, 15}, {4, 28}, {4, 29}, {4, 30}, {4, 31}, {4, 32}, {4, 34},
			{5, 13}, {5, 17}, {5, 28}, {5, 29}, {5, 30}, {5, 31}, {5, 32},
			{6, 15}, {6, 28}, {6, 29}, {6, 30}, {6, 31}, {6, 32}
		};
		controllerLeftGripAsciiCoords =
		{
			{3, 6}, {4, 5}, {5, 4}, {6, 3},
			{7, 2}, {7, 10},
			{8, 1}, {8, 9},
			{9, 0}, {9, 8},
			{10, 0}, {10, 1}, {10, 2}, {10, 3}, {10, 4}, {10, 5}, {10, 6}, {10, 7}
		};
		controllerRightGripAsciiCoords =
		{
			{3, 38}, {4, 39}, {5, 40}, {6, 41},
			{7, 34}, {7, 42},
			{8, 35}, {8, 43},
			{9, 36}, {9, 44},
			{10, 37}, {10, 38}, {10, 39}, {10, 40}, {10, 41}, {10, 42}, {10, 43}, {10, 44}
		};

		controllerPlayerLightsAsciiCoords = {8, 19};
		controllerAsciiArt = std::array<std::wstring, 11>
		{
			/*
			L"        ⎽╭────╮               ╭────╮⎽",
			L"       ╱╱───────────────────────────╲╲",
			L"      ╱╱ ╭───╮  ━            ✚    Ⓧ  ╲╲",
			L"      ╱  │ ○ │    ◘        ⌂    Ⓨ   Ⓐ ╲",
			L"     ╱   ╰───╯ ⮉            ╭───╮ Ⓑ    ╲",
			L"    ╱        ⮈   ⮊          │ ○ │       ╲",
			L"   ╱           ⮋            ╰───╯        ╲",
			L"  ╱       ╱───────────────────────╲       ╲",
			L" ╱       ╱                         ╲       ╲",
			L"╱       ╱                           ╲       ╲",
			L"⎝⎽⎽⎽⎽⎽⎽⎠                             ⎝⎽⎽⎽⎽⎽⎽⎠",
			*/
			std::format(L"        {}{}               {}{}", bs.ZL ? L' ' : L'⎽', bs.L ? L"⎽⎽⎽⎽⎽⎽" : L"╭────╮", bs.R ? L"⎽⎽⎽⎽⎽⎽" : L"╭────╮", bs.ZR ? L' ' : L'⎽'),
			std::format(L"       {}╱───────────────────────────╲{}", bs.ZL ? L'⎽' : L'╱', bs.ZR ? L'⎽' : L'╲'),
			std::format(L"      ╱╱ {}  {}            {}    {}  ╲╲", leftJoystickHatAsciiArt.at(0), bs.Minus ? L'-' : L'━', bs.Plus ? L'+' : L'✚', bs.X ? L'⓿' : L'Ⓧ'),
			std::format(L"      ╱  {}    {}        {}    {}   {} ╲", leftJoystickHatAsciiArt.at(1), bs.Capture ? L'■' : L'◘', bs.Home ? L'△' : L'⌂', bs.Y ? L'⓿' : L'Ⓨ', bs.A ? L'⓿' : L'Ⓐ'),
			std::format(L"     ╱   {} {}            {} {}    ╲", leftJoystickHatAsciiArt.at(2), bs.Up ? L'↑' : L'⮉', rightJoystickHatAsciiArt.at(0), bs.B ? L'⓿' : L'Ⓑ'),
			std::format(L"    ╱        {}   {}          {}       ╲", bs.Left ? L'←' : L'⮈', bs.Right ? L'→' : L'⮊', rightJoystickHatAsciiArt.at(1)),
			std::format(L"   ╱           {}            {}        ╲", bs.Down ? L'↓' : L'⮋', rightJoystickHatAsciiArt.at(2)),
			std::format(L"  ╱       ╱───────────────────────╲       ╲"),
			std::format(L" ╱       ╱         {}         ╲       ╲", generatePlayerLightsAsciiArt(controller.getPlayerLightBitField())),
			std::format(L"╱       ╱                           ╲       ╲"),
			std::format(L"⎝⎽⎽⎽⎽⎽⎽⎠                             ⎝⎽⎽⎽⎽⎽⎽⎠")
		};
	} else if(controllerType == ControllerType::LeftJoycon)
	{
		controllerButtonAsciiCoords =
		{
			{2, 9}, {2, 10}, {2, 11}, {2, 12}, {2, 13}, {2, 14}, {2, 30}, {2, 31}, {2, 32}, {2, 33}, {2, 34}, {2, 35},
			{3, 9}, {3, 10}, {3, 11}, {3, 12}, {3, 13}, {3, 14}, {3, 30}, {3, 31}, {3, 32}, {3, 33}, {3, 34}, {3, 35},
			{4, 2},
			{5, 8}, {5, 9}, {5, 10}, {5, 11}, {5, 12}, {5, 29}, {5, 35},
			{6, 8}, {6, 9}, {6, 10}, {6, 11}, {6, 12}, {6, 27}, {6, 31},
			{7, 8}, {7, 9}, {7, 10}, {7, 11}, {7, 12}, {7, 29},
		};
		controllerPlayerLightsAsciiCoords = {1, 19};
		controllerAsciiArt = std::array<std::wstring, 11>
		{
			/*
			L"",
			L"",
			L"         ╭────╮               ╭────╮",
			L"┌────────╯ SL ╰───────────────╯ SR ╰────────┐",
			L"│ ❚                                         │",
			L"│       ╭───╮                ⮉     ◘        │",
			L"│       │ ○ │              ⮈   ⮊            │",
			L"⎝       ╰───╯                ⮋              ⎠",
			L" ╲⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽╱",
			L"",
			L""
			*/
			std::format(L""),
			std::format(L"                   {}", generatePlayerLightsAsciiArt(controller.getPlayerLightBitField())),
			std::format(L"         {}               {}", bs.LeftSL ? L"⎽⎽⎽⎽⎽⎽" : L"╭────╮", bs.LeftSR ? L"⎽⎽⎽⎽⎽⎽" : L"╭────╮"),
			std::format(L"┌────────╯ SL ╰───────────────╯ SR ╰────────┐"),
			std::format(L"│ {}                                         │", bs.Minus ? L'|' : L'❚'),
			std::format(L"│       {}                {}     {}        │", leftJoystickHatAsciiArt.at(0), bs.Right ? L'↑' : L'⮉', bs.Capture ? L'■' : L'◘'),
			std::format(L"│       {}              {}   {}            │", leftJoystickHatAsciiArt.at(1), bs.Up ? L'←' : L'⮈', bs.Down ? L'→' : L'⮊'),
			std::format(L"⎝       {}                {}              ⎠", leftJoystickHatAsciiArt.at(2), bs.Left ? L'↓' : L'⮋'),
			std::format(L" ╲⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽╱"),
			std::format(L""),
			std::format(L"")
		};
	} else
	{
		controllerButtonAsciiCoords =
		{
			{2, 9}, {2, 10}, {2, 11}, {2, 12}, {2, 13}, {2, 14}, {2, 30}, {2, 31}, {2, 32}, {2, 33}, {2, 34}, {2, 35},
			{3, 9}, {3, 10}, {3, 11}, {3, 12}, {3, 13}, {3, 14}, {3, 30}, {3, 31}, {3, 32}, {3, 33}, {3, 34}, {3, 35},
			{4, 42},
			{5, 9}, {5, 15}, {5, 16}, {5, 17}, {5, 18}, {5, 19}, {5, 37},
			{6, 15}, {6, 16}, {6, 17}, {6, 18}, {6, 19}, {6, 35}, {6, 39},
			{7, 15}, {7, 16}, {7, 17}, {7, 18}, {7, 19}, {7, 37}
		};
		controllerPlayerLightsAsciiCoords = {1, 19};
		controllerAsciiArt = std::array<std::wstring, 11>
		{
			/*
			L"",
			L"",
			L"         ╭────╮               ╭────╮",
			L"┌────────╯ SL ╰───────────────╯ SR ╰────────┐",
			L"│                                         ✚ │",
			L"│        ⌂     ╭───╮                 Ⓨ      │",
			L"│              │ ○ │               Ⓑ   Ⓧ    │",
			L"⎝              ╰───╯                 Ⓐ      ⎠",
			L" ╲⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽╱",
			L"",
			L""
			*/
			std::format(L""),
			std::format(L"                   {}", generatePlayerLightsAsciiArt(controller.getPlayerLightBitField())),
			std::format(L"         {}               {}", bs.RightSL ? L"⎽⎽⎽⎽⎽⎽" : L"╭────╮", bs.RightSR ? L"⎽⎽⎽⎽⎽⎽" : L"╭────╮"),
			std::format(L"┌────────╯ SL ╰───────────────╯ SR ╰────────┐"),
			std::format(L"│                                         {} │", bs.Plus ? L'+' : L'✚'),
			std::format(L"│        {}     {}                 {}      │", bs.Home ? L'△' : L'⌂', leftJoystickHatAsciiArt.at(0), bs.Y ? L'⓿' : L'Ⓨ'),
			std::format(L"│              {}               {}   {}    │", leftJoystickHatAsciiArt.at(1), bs.B ? L'⓿' : L'Ⓑ', bs.X ? L'⓿' : L'Ⓧ'),
			std::format(L"⎝              {}                 {}      ⎠", leftJoystickHatAsciiArt.at(2), bs.A ? L'⓿' : L'Ⓐ'),
			std::format(L" ╲⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽⎽╱"),
			std::format(L""),
			std::format(L"")
		};
	}

	for(size_t y = 0; y < controllerAsciiArt.size(); ++y)
	{
		wattron(window, COLOR_PAIR(bodyColorPairId));
		mvwaddwstr(window, startY + y, startX, controllerAsciiArt.at(y).c_str());
		wattroff(window, COLOR_PAIR(bodyColorPairId));
	}

	for(size_t x = 0; x < controllerButtonAsciiCoords.size(); ++x)
	{
		mvwchgat(window, startY + controllerButtonAsciiCoords.at(x).first, startX + controllerButtonAsciiCoords.at(x).second, 1, A_COLOR, buttonsColorPairId, NULL);
	}

	for(size_t x = 0; x < controllerLeftGripAsciiCoords.size(); ++x)
	{
		mvwchgat(window, startY + controllerLeftGripAsciiCoords.at(x).first, startX + controllerLeftGripAsciiCoords.at(x).second, 1, A_COLOR, leftGripColorPairId, NULL);
	}

	for(size_t x = 0; x < controllerRightGripAsciiCoords.size(); ++x)
	{
		mvwchgat(window, startY + controllerRightGripAsciiCoords.at(x).first, startX + controllerRightGripAsciiCoords.at(x).second, 1, A_COLOR, rightGripColorPairId, NULL);
	}

	mvwchgat(window, startY + controllerPlayerLightsAsciiCoords.first, startX + controllerPlayerLightsAsciiCoords.second, 7, A_COLOR, playerLightColorPairId, NULL);

	return 11; //lines printed. fix magic number later. Tuesday, April 14, 2026, 21:44:00
}

void initColors(Color bodyColor, Color buttonsColor, Color leftGripColor, Color rightGripColor)
{
	const int backgroundColor = -1;

	//scale colors from 0-255 to 0-1000 color scale, since ncurses uses 0-1000 for some reason
	unsigned int bodyColorR = ((double)bodyColor.r / 255) * 1000;
	unsigned int bodyColorG = ((double)bodyColor.g / 255) * 1000;
	unsigned int bodyColorB = ((double)bodyColor.b / 255) * 1000;
	unsigned int buttonsColorR = ((double)buttonsColor.r / 255) * 1000;
	unsigned int buttonsColorG = ((double)buttonsColor.g / 255) * 1000;
	unsigned int buttonsColorB = ((double)buttonsColor.b / 255) * 1000;
	unsigned int leftGripColorR = ((double)leftGripColor.r / 255) * 1000;
	unsigned int leftGripColorG = ((double)leftGripColor.g / 255) * 1000;
	unsigned int leftGripColorB = ((double)leftGripColor.b / 255) * 1000;
	unsigned int rightGripColorR = ((double)rightGripColor.r / 255) * 1000;
	unsigned int rightGripColorG = ((double)rightGripColor.g / 255) * 1000;
	unsigned int rightGripColorB = ((double)rightGripColor.b / 255) * 1000;

	init_color(bodyColorId, bodyColorR, bodyColorG, bodyColorB);
	init_color(bodyColorRId, bodyColorR, 0, 0);
	init_color(bodyColorGId, 0, bodyColorG, 0);
	init_color(bodyColorBId, 0, 0, bodyColorB);
	init_color(buttonsColorId, buttonsColorR, buttonsColorG, buttonsColorB);
	init_color(buttonsColorRId, buttonsColorR, 0, 0);
	init_color(buttonsColorGId, 0, buttonsColorG, 0);
	init_color(buttonsColorBId, 0, 0, buttonsColorB);
	init_color(leftGripColorId, leftGripColorR, leftGripColorG, leftGripColorB);
	init_color(leftGripColorRId, leftGripColorR, 0, 0);
	init_color(leftGripColorGId, 0, leftGripColorG, 0);
	init_color(leftGripColorBId, 0, 0, leftGripColorB);
	init_color(rightGripColorId, rightGripColorR, rightGripColorG, rightGripColorB);
	init_color(rightGripColorRId, rightGripColorR, 0, 0);
	init_color(rightGripColorGId, 0, rightGripColorG, 0);
	init_color(rightGripColorBId, 0, 0, rightGripColorB);
	init_color(playerLightColorId, 0, 1000, 0);
	init_pair(bodyColorPairId, bodyColorId, backgroundColor);
	init_pair(bodyColorPairRId, bodyColorRId, backgroundColor);
	init_pair(bodyColorPairGId, bodyColorGId, backgroundColor);
	init_pair(bodyColorPairBId, bodyColorBId, backgroundColor);
	init_pair(buttonsColorPairId, buttonsColorId, backgroundColor);
	init_pair(buttonsColorPairRId, buttonsColorRId, backgroundColor);
	init_pair(buttonsColorPairGId, buttonsColorGId, backgroundColor);
	init_pair(buttonsColorPairBId, buttonsColorBId, backgroundColor);
	init_pair(leftGripColorPairId, leftGripColorId, backgroundColor);
	init_pair(leftGripColorPairRId, leftGripColorRId, backgroundColor);
	init_pair(leftGripColorPairGId, leftGripColorGId, backgroundColor);
	init_pair(leftGripColorPairBId, leftGripColorBId, backgroundColor);
	init_pair(rightGripColorPairId, rightGripColorId, backgroundColor);
	init_pair(rightGripColorPairRId, rightGripColorRId, backgroundColor);
	init_pair(rightGripColorPairGId, rightGripColorGId, backgroundColor);
	init_pair(rightGripColorPairBId, rightGripColorBId, backgroundColor);
	init_pair(playerLightColorPairId, playerLightColorId, backgroundColor);
}

bool loadColorsFromFile(const std::filesystem::path& path, Color& bodyColor, Color& buttonsColor, Color& leftGripColor, Color& rightGripColor)
{

	const std::string printPrefix = "[fstream read]";
	MessageQueue& messageQueue = MessageQueue::getInstance();

	if(std::filesystem::is_empty(path))
	{
		messageQueue.queueMessage(std::format("{} file is empty!", printPrefix));
		return false;
	}

	std::fstream read(path, std::fstream::in);
	if(read.fail())
	{
		messageQueue.queueMessage(std::format("{} failed to read from {}", printPrefix, path.string()));
		return false;
	}

	std::function<bool(std::string, Color&)> stringToColor = [](std::string input, Color& color) -> bool
	{
		std::vector<int> nums;

		int firstNumIndex = -1;
		int secondNumIndex = -1;
		for(size_t x = 0; x < input.size(); ++x)
		{
			if(std::isdigit(input.at(x)))
			{
				if(firstNumIndex == -1)
				{
					firstNumIndex = x;
					secondNumIndex = x + 1;
				} else
				{
					secondNumIndex = x + 1;
				}
			}
			if
			(
				(
					firstNumIndex != -1 &&
					secondNumIndex != -1
				) &&
				(
					x + 1 == input.size() ||
					!std::isdigit(input.at(x))
				)
			)
			{
				nums.push_back(std::stoi(input.substr(firstNumIndex, secondNumIndex - firstNumIndex)));
				firstNumIndex = -1;
				secondNumIndex = -1;
			}

			if(nums.size() >= 3)
			{
				color.r = nums.at(0);
				color.g = nums.at(1);
				color.b = nums.at(2);
				return true;
			}
		}
		return false;
	};

	Color tempColor;
	std::string getlinestring;
	bool thingsWentSmoothly = true;
	unsigned int lineNumber = 1;
	while(std::getline(read, getlinestring))
	{
		for(size_t x = 0; x < getlinestring.size(); ++x)
		{
			getlinestring.at(x) = std::tolower(getlinestring.at(x));
		}

		bool badStringToColor = false;
		if(getlinestring.find("body") != std::string::npos)
		{
			if(stringToColor(getlinestring, tempColor))
			{
				bodyColor = tempColor;
			} else
			{
				badStringToColor = true;
				thingsWentSmoothly = false;
			}
		} else if(getlinestring.find("buttons") != std::string::npos)
		{
			if(stringToColor(getlinestring, tempColor))
			{
				buttonsColor = tempColor;
			} else
			{
				badStringToColor = true;
				thingsWentSmoothly = false;
			}
		} else if(getlinestring.find("leftgrip") != std::string::npos)
		{
			if(stringToColor(getlinestring, tempColor))
			{
				leftGripColor = tempColor;
			} else
			{
				badStringToColor = true;
				thingsWentSmoothly = false;
			}
		} else if(getlinestring.find("rightgrip") != std::string::npos)
		{
			if(stringToColor(getlinestring, tempColor))
			{
				rightGripColor = tempColor;
			} else
			{
				badStringToColor = true;
				thingsWentSmoothly = false;
			}
		}

		if(badStringToColor)
		{
			messageQueue.queueMessage
			(
				std::format
				(
					"{} something went wrong while trying to parse line {} in file \"{}\" on:\n{}",
					printPrefix,
					lineNumber,
					path.string(),
					getlinestring
				)
			);
		}

		++lineNumber;
	}

	return thingsWentSmoothly;
}

bool writeColorsToFile(const std::filesystem::path& path, const Color bodyColor, const Color buttonsColor, const Color leftGripColor, const Color rightGripColor)
{
	const std::string printPrefix = "[fstream write]";
	MessageQueue& messageQueue = MessageQueue::getInstance();

	std::fstream write(path, std::fstream::out);
	if(write.fail())
	{
		messageQueue.queueMessage(std::format("{} failed to write to {}", printPrefix, path.string()));
		return false;
	}

	write << "body " << std::to_string(bodyColor.r) << ' ' << std::to_string(bodyColor.g) << ' ' << std::to_string(bodyColor.b) << '\n';
	write << "buttons " << std::to_string(buttonsColor.r) << ' ' << std::to_string(buttonsColor.g) << ' ' << std::to_string(buttonsColor.b) << '\n';
	write << "leftGrip " << std::to_string(leftGripColor.r) << ' ' << std::to_string(leftGripColor.g) << ' ' << std::to_string(leftGripColor.b) << '\n';
	write << "rightGrip " << std::to_string(rightGripColor.r) << ' ' << std::to_string(rightGripColor.g) << ' ' << std::to_string(rightGripColor.b) << '\n';
	return true;
}

std::pair<unsigned int, unsigned int> printColorSliderAscii
(
	std::string title,
	WINDOW* window,
	unsigned int startY,
	unsigned int startX,
	unsigned int colorPairId,
	unsigned int colorPairRId,
	unsigned int colorPairGId,
	unsigned int colorPairBId,
	bool RUpSelected,
	bool RDownSelected,
	bool GUpSelected,
	bool GDownSelected,
	bool BUpSelected,
	bool BDownSelected,
	bool RSelected,
	bool GSelected,
	bool BSelected,
	Color color
)
{
	wattron(window, A_BOLD);
	wattron(window, A_REVERSE);
	mvwprintw(window, startY, startX, "%s", title.c_str());
	wattroff(window, A_REVERSE);
	wattroff(window, A_BOLD);
	wattron(window, COLOR_PAIR(colorPairId));
	mvwprintw(window, ++startY, startX, "█████████████████");
	wattroff(window, COLOR_PAIR(colorPairId));
	wattron(window, COLOR_PAIR(colorPairRId));
	mvwprintw(window, ++startY, startX, "█████");
	wattroff(window, COLOR_PAIR(colorPairRId));
	wattron(window, COLOR_PAIR(colorPairGId));
	mvwprintw(window, startY, startX += 6, "█████");
	wattroff(window, COLOR_PAIR(colorPairGId));
	wattron(window, COLOR_PAIR(colorPairBId));
	mvwprintw(window, startY, startX += 6, "█████");
	wattroff(window, COLOR_PAIR(colorPairBId));
	startX -= 12;
	if(RUpSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX, "  ⌃  ");
	if(RUpSelected){ wattroff(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX, "  R  ");
	if(RSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX, "(%03d)", color.r);
	if(RSelected){ wattroff(window, A_REVERSE); }
	if(RDownSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX, "  ⌄  ");
	if(RDownSelected){ wattroff(window, A_REVERSE); }
	startY -= 4;
	if(GUpSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 6, "  ⌃  ");
	if(GUpSelected){ wattroff(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 6, "  G  ");
	if(GSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 6, "(%03d)", color.g);
	if(GSelected){ wattroff(window, A_REVERSE); }
	if(GDownSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 6, "  ⌄  ");
	if(GDownSelected){ wattroff(window, A_REVERSE); }
	startY -= 4;
	if(BUpSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 12, "  ⌃  ");
	if(BUpSelected){ wattroff(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 12, "  B  ");
	if(BSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 12, "(%03d)", color.b);
	if(BSelected){ wattroff(window, A_REVERSE); }
	if(BDownSelected){ wattron(window, A_REVERSE); }
	mvwprintw(window, ++startY, startX + 12, "  ⌄  ");
	if(BDownSelected){ wattroff(window, A_REVERSE); }

	//lines printed. fix magic number later. bad habit. Saturday, April 18, 2026, 19:45:22
	//form (y, x) pair
	return std::pair<unsigned int, unsigned int>{6, 17};
}

int main(int argc, char** argv)
{
	const std::string printPrefix = "[joyconspoofer]";
	if(geteuid() != 0 && argc == 1)
	{
		std::println(stderr, "{} must be run as root!", printPrefix);
		exit(EXIT_FAILURE);
	}

	//testing mode, just don't do anything bluetooth or sudo related idk
	bool testingMode = false;
	if(argc != 1)
	{
		testingMode = true;
	}

	//unicode support
	std::setlocale(LC_ALL, "");

	initscr();
	raw(); //pass in ctrl-c ctrl-z and stuff
	keypad(stdscr, true); //allows arrow keys and function keys and mouse events
	noecho();
	curs_set(0); //0 invisible, 1 terminal-specific normal, 2 terminal-specific very visible

	if(!has_colors() || !can_change_color())
	{
		endwin();
		std::println("{} your terminal doesn't have colors!", printPrefix);
		exit(EXIT_FAILURE);
	}
	start_color();
	use_default_colors(); //allows for -1 for transparent background

	const std::filesystem::path colorsDirectory("colors");
	const std::filesystem::path defaultSavedColorsPath(colorsDirectory / "DefaultSave");

	MessageQueue& messageQueue = MessageQueue::getInstance();
	std::unique_ptr<Controller> controllerPtr;
	Color bodyColor;
	Color buttonsColor;
	Color leftGripColor;
	Color rightGripColor;
	Color prevBodyColor;
	Color prevButtonsColor;
	Color prevLeftGripColor;
	Color prevRightGripColor;
	if(loadColorsFromFile(defaultSavedColorsPath, bodyColor, buttonsColor, leftGripColor, rightGripColor))
	{
		messageQueue.queueMessage(std::format("{} loaded previously saved colors from \"{}\"", printPrefix, defaultSavedColorsPath.string()));
	}
	initColors(bodyColor, buttonsColor, leftGripColor, rightGripColor);

	int screenHeight;
	int screenWidth;
	getmaxyx(stdscr, screenHeight, screenWidth);

	unsigned int mainWindowHeight = screenHeight;
	unsigned int mainWindowWidth = screenWidth / 2;
	unsigned int mainWindowY = 0;
	unsigned int mainWindowX = 0;
	WINDOW* mainWindow = newwin(mainWindowHeight, mainWindowWidth, mainWindowY, mainWindowX);
	wresize(mainWindow, mainWindowHeight, mainWindowWidth);

	unsigned int messagesWindowHeight = screenHeight;
	unsigned int messagesWindowWidth = screenWidth - mainWindowWidth;
	unsigned int messagesWindowY = 0;
	unsigned int messagesWindowX = mainWindowWidth + 1;
	WINDOW* messagesWindow = newwin(messagesWindowHeight, messagesWindowWidth, messagesWindowY, messagesWindowX);
	scrollok(messagesWindow, true);

	int input = ' ';
	int getchTimeoutMilliseconds = 15;
	timeout(getchTimeoutMilliseconds);
	bool forcePrintNextFrame = true;
	bool forceClearNextFrame = false;
	bool quitButtonPressed = false;
	bool colorChangeMenu = false;
	bool saveButtonPressed = false;
	bool showAreYouSure = false;
	bool shouldRun = true;
	while(shouldRun)
	{
		input = getch();

		bool controllerButtonsOrSticksUpdated = false;
		if(controllerPtr != nullptr && (controllerPtr->buttonsUpdated() || controllerPtr->sticksUpdated()))
		{
			controllerButtonsOrSticksUpdated = true;
		}

		if(input != ERR || forcePrintNextFrame || controllerButtonsOrSticksUpdated)
		{
			if(forcePrintNextFrame)
			{
				forcePrintNextFrame = false;
			}
			if(forceClearNextFrame)
			{
				forceClearNextFrame = false;
				wclear(mainWindow);
			}

			unsigned int printYCoord = 0;
			unsigned int printXCoord = 0;
			if(input == KEY_RESIZE)
			{
				getmaxyx(stdscr, screenHeight, screenWidth);
				mainWindowHeight = screenHeight;
				mainWindowWidth = screenWidth / 2;
				wresize(mainWindow, mainWindowHeight, mainWindowWidth);

				messagesWindowHeight = screenHeight;
				messagesWindowWidth = screenWidth - mainWindowWidth;
				messagesWindowY = 0;
				messagesWindowX = mainWindowX + mainWindowWidth;
				wresize(messagesWindow, messagesWindowHeight, messagesWindowWidth);
				mvwin(messagesWindow, messagesWindowY, messagesWindowX);
			}

			if(colorChangeMenu)
			{
				if(input == 'q' && !quitButtonPressed && !showAreYouSure)
				{
					quitButtonPressed = true;
					showAreYouSure = true;
				} else if(input == 's' && !saveButtonPressed && !showAreYouSure)
				{
					saveButtonPressed = true;
					showAreYouSure = true;
				} else if(input == 'y' && showAreYouSure)
				{
					forcePrintNextFrame = true;
					if(quitButtonPressed)
					{
						colorChangeMenu = false;
						forceClearNextFrame = true;
					} else if(saveButtonPressed)
					{
						if(writeColorsToFile(defaultSavedColorsPath, bodyColor, buttonsColor, leftGripColor, rightGripColor))
						{
							messageQueue.queueMessage(std::format("{} successfully wrote colors to file \"{}\"", printPrefix, defaultSavedColorsPath.string()));
						}
						initColors(bodyColor, buttonsColor, leftGripColor, rightGripColor);
						if(controllerPtr != nullptr)
						{
							controllerPtr->setBodyColor(bodyColor);
							controllerPtr->setButtonsColor(buttonsColor);
							controllerPtr->setLeftGripColor(leftGripColor);
							controllerPtr->setRightGripColor(rightGripColor);
						}
					}
				} else
				{
					quitButtonPressed = false;
					saveButtonPressed = false;
					showAreYouSure = false;
				}

				if(quitButtonPressed && showAreYouSure)
				{
					mvwprintw(mainWindow, printYCoord, 0, "quit color change menu? 'y' to continue, else abort");
				} else
				{
					mvwprintw(mainWindow, printYCoord, 0, "press 'q' to quit color change menu                ");
				}
				if(saveButtonPressed && showAreYouSure)
				{
					mvwprintw(mainWindow, ++printYCoord, 0, "save current colors to file? 'y' to continue, else abort");
				} else
				{
					mvwprintw(mainWindow, ++printYCoord, 0, "press 's' to save current colors to file                ");
				}

				mvwprintw(mainWindow, ++printYCoord, 0, "[←/→][h/l] to move to next color slider");
				mvwprintw(mainWindow, ++printYCoord, 0, "[H/L]      to move to next color slider group");
				mvwprintw(mainWindow, ++printYCoord, 0, "[↑/↓][k/j] to increase/decrease selected value by 1");
				mvwprintw(mainWindow, ++printYCoord, 0, "[K/J]      to increase/decrease selected value by 5");

				const int colorChangeMenuCursorMax = 11;
				const int colorChangeMenuCursorMin = 0;
				static int colorChangeMenuCursor = 0;
				if(input == 'h' || input == KEY_LEFT)
				{
					if(colorChangeMenuCursor == colorChangeMenuCursorMin)
					{
						colorChangeMenuCursor = colorChangeMenuCursorMax;
					} else
					{
						--colorChangeMenuCursor;
					}
				} else if(input == 'l' || input == KEY_RIGHT)
				{
					if(colorChangeMenuCursor == colorChangeMenuCursorMax)
					{
						colorChangeMenuCursor = colorChangeMenuCursorMin;
					} else
					{
						++colorChangeMenuCursor;
					}
				} else if(input == 'H')
				{
					//potentially buggy jumping? idk. Sunday, April 19, 2026, 13:24:53
					colorChangeMenuCursor -= 3;
					if(colorChangeMenuCursor < colorChangeMenuCursorMin)
					{
						colorChangeMenuCursor += colorChangeMenuCursorMax + 1;
					}
				} else if(input == 'L')
				{
					colorChangeMenuCursor += 3;
					if(colorChangeMenuCursor > colorChangeMenuCursorMax)
					{
						colorChangeMenuCursor -= colorChangeMenuCursorMax + 1;
					}
				}

				bool up = false;
				bool down = false;
				int deltaColorValue = 1;
				if(input == 'k' || input == 'K' || input == KEY_UP)
				{
					up = true;
				} else if(input == 'j' || input == 'J' || input == KEY_DOWN)
				{
					down = true;
				}
				if(up || down)
				{
					forcePrintNextFrame = true;
				}
				if(input == 'K' || input == 'J')
				{
					deltaColorValue = 5;
				}

				bool reInitColors = false;
				if(colorChangeMenuCursor == 0)
				{
					if(up)
					{
						bodyColor.r += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						bodyColor.r -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 1)
				{
					if(up)
					{
						bodyColor.g += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						bodyColor.g -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 2)
				{
					if(up)
					{
						bodyColor.b += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						bodyColor.b -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 3)
				{
					if(up)
					{
						buttonsColor.r += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						buttonsColor.r -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 4)
				{
					if(up)
					{
						buttonsColor.g += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						buttonsColor.g -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 5)
				{
					if(up)
					{
						buttonsColor.b += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						buttonsColor.b -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 6)
				{
					if(up)
					{
						leftGripColor.r += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						leftGripColor.r -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 7)
				{
					if(up)
					{
						leftGripColor.g += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						leftGripColor.g -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 8)
				{
					if(up)
					{
						leftGripColor.b += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						leftGripColor.b -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 9)
				{
					if(up)
					{
						rightGripColor.r += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						rightGripColor.r -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 10)
				{
					if(up)
					{
						rightGripColor.g += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						rightGripColor.g -= deltaColorValue;
						reInitColors = true;
					}
				} else if(colorChangeMenuCursor == 11)
				{
					if(up)
					{
						rightGripColor.b += deltaColorValue;
						reInitColors = true;
					} else if(down)
					{
						rightGripColor.b -= deltaColorValue;
						reInitColors = true;
					}
				}

				if(reInitColors)
				{
					initColors
					(
						bodyColor,
						buttonsColor,
						leftGripColor,
						rightGripColor
					);
				}

				//kinda gross. fix this later. Sunday, April 19, 2026, 12:38:55
				const int spacingBetweenColorSliders = 3;
				++printYCoord;
				std::pair<unsigned int, unsigned int> linesPrinted;
				linesPrinted = printColorSliderAscii
				(
					"body color",
					mainWindow,
					++printYCoord,
					printXCoord,
					bodyColorPairId,
					bodyColorPairRId,
					bodyColorPairGId,
					bodyColorPairBId,
					colorChangeMenuCursor == 0 && up,
					colorChangeMenuCursor == 0 && down,
					colorChangeMenuCursor == 1 && up,
					colorChangeMenuCursor == 1 && down,
					colorChangeMenuCursor == 2 && up,
					colorChangeMenuCursor == 2 && down,
					colorChangeMenuCursor == 0 ? true : false,
					colorChangeMenuCursor == 1 ? true : false,
					colorChangeMenuCursor == 2 ? true : false,
					bodyColor
				);
				printXCoord += linesPrinted.second + spacingBetweenColorSliders;
				linesPrinted = printColorSliderAscii
				(
					"buttons color",
					mainWindow,
					printYCoord,
					printXCoord,
					buttonsColorPairId,
					buttonsColorPairRId,
					buttonsColorPairGId,
					buttonsColorPairBId,
					colorChangeMenuCursor == 3 && up,
					colorChangeMenuCursor == 3 && down,
					colorChangeMenuCursor == 4 && up,
					colorChangeMenuCursor == 4 && down,
					colorChangeMenuCursor == 5 && up,
					colorChangeMenuCursor == 5 && down,
					colorChangeMenuCursor == 3 ? true : false,
					colorChangeMenuCursor == 4 ? true : false,
					colorChangeMenuCursor == 5 ? true : false,
					buttonsColor
				);
				printXCoord += linesPrinted.second + spacingBetweenColorSliders;
				linesPrinted = printColorSliderAscii
				(
					"left grip color",
					mainWindow,
					printYCoord,
					printXCoord,
					leftGripColorPairId,
					leftGripColorPairRId,
					leftGripColorPairGId,
					leftGripColorPairBId,
					colorChangeMenuCursor == 6 && up,
					colorChangeMenuCursor == 6 && down,
					colorChangeMenuCursor == 7 && up,
					colorChangeMenuCursor == 7 && down,
					colorChangeMenuCursor == 8 && up,
					colorChangeMenuCursor == 8 && down,
					colorChangeMenuCursor == 6 ? true : false,
					colorChangeMenuCursor == 7 ? true : false,
					colorChangeMenuCursor == 8 ? true : false,
					leftGripColor
				);
				printXCoord += linesPrinted.second + spacingBetweenColorSliders;
				linesPrinted = printColorSliderAscii
				(
					"right grip color",
					mainWindow,
					printYCoord,
					printXCoord,
					rightGripColorPairId,
					rightGripColorPairRId,
					rightGripColorPairGId,
					rightGripColorPairBId,
					colorChangeMenuCursor == 9 && up,
					colorChangeMenuCursor == 9 && down,
					colorChangeMenuCursor == 10 && up,
					colorChangeMenuCursor == 10 && down,
					colorChangeMenuCursor == 11 && up,
					colorChangeMenuCursor == 11 && down,
					colorChangeMenuCursor == 9 ? true : false,
					colorChangeMenuCursor == 10 ? true : false,
					colorChangeMenuCursor == 11 ? true : false,
					rightGripColor
				);
				printYCoord += linesPrinted.first;

				++printYCoord;
				mvwprintw(mainWindow, ++printYCoord, 0, "[u/i]   to traverse saved color profiles");
				mvwprintw(mainWindow, ++printYCoord, 0, "[Enter] to load saved color profile");
				++printYCoord;

				//kinda inefficient? fix later idk. Sunday, April 19, 2026, 18:12:58
				std::vector<std::filesystem::path> files;
				if(std::filesystem::exists(colorsDirectory))
				{
					for
					(
						std::filesystem::directory_iterator it(colorsDirectory);
						it != std::filesystem::directory_iterator();
						++it
					)
					{
						files.push_back(*it);
					}
				}

				static unsigned int filesCursor = 0;
				if(files.empty())
				{
					filesCursor = 0;
				} else
				{
					if(filesCursor >= files.size())
					{
						filesCursor = files.size() - 1;
					}
					if(input == 'i')
					{
						filesCursor += 1;
						if(filesCursor >= files.size())
						{
							filesCursor = 0;
						}
					} else if(input == 'u')
					{
						if(filesCursor == 0)
						{
							filesCursor = files.size() - 1;
						} else
						{
							filesCursor -= 1;
						}
					}
				}

				wclrtobot(mainWindow);
				mvwprintw(mainWindow, ++printYCoord, 0, "%s/", std::filesystem::current_path().filename().c_str());
				if(files.empty())
				{
					mvwprintw(mainWindow, ++printYCoord, 0, "╰[empty]");
				} else
				{
					for(size_t x = 0; x < files.size(); ++x)
					{
						if(x == filesCursor) { wattron(mainWindow, A_REVERSE); }
						mvwprintw(mainWindow, ++printYCoord, 0, "%s─%s", x + 1 < files.size() ? "├" : "╰", files.at(x).c_str());
						if(x == filesCursor) { wattroff(mainWindow, A_REVERSE); }
					}

					++printYCoord;
					wattron(mainWindow, A_BOLD);
					mvwprintw(mainWindow, ++printYCoord, 0, "selected file preview:");
					wattroff(mainWindow, A_BOLD);
					std::string getlinestring;
					std::fstream read;
					read.open(files.at(filesCursor), std::fstream::in);
					if(read.fail())
					{
						messageQueue.queueMessage(std::format("{} failed to load file preview from file \"{}\"", printPrefix, files.at(filesCursor).string()));
					} else
					{
						while(std::getline(read, getlinestring))
						{
							mvwprintw(mainWindow, ++printYCoord, 0, "%s", getlinestring.c_str());
						}
					}

					if
					(
						input == KEY_ENTER ||
						input == '\r' ||
						input == '\n'
					)
					{
						if(loadColorsFromFile(files.at(filesCursor), bodyColor, buttonsColor, leftGripColor, rightGripColor))
						{
							initColors(bodyColor, buttonsColor, leftGripColor, rightGripColor);
							forcePrintNextFrame = true;
							messageQueue.queueMessage(std::format("{} successfully loaded colors from file \"{}\"", printPrefix, files.at(filesCursor).string()));
						}
						forcePrintNextFrame = true;
					}
				}
			} else
			{
				if(input == '`' && controllerPtr != nullptr)
				{
					bool enableKeyboardControls = !controllerPtr->isKeyboardEnabled();
					controllerPtr->setKeyboardEnabled(enableKeyboardControls);
					messageQueue.queueMessage(std::format("{} keyboard controls {}", printPrefix, enableKeyboardControls ? "enabled" : "disabled"));
					wclear(mainWindow);
				}

				if
				(
					controllerPtr == nullptr ||
					(controllerPtr != nullptr && !controllerPtr->isKeyboardEnabled())
				)
				{
					if(input == 'y' && quitButtonPressed)
					{
						shouldRun = false;
					} else if(input == 'q')
					{
						quitButtonPressed = true;
					} else
					{
						quitButtonPressed = false;
					}

					if(input == 'R')
					{
						controllerPtr.reset();
						wclear(mainWindow);
					} else if(input == 'C')
					{
						colorChangeMenu = true;
						prevBodyColor = bodyColor;
						prevButtonsColor = buttonsColor;
						prevLeftGripColor = leftGripColor;
						prevRightGripColor = rightGripColor;
						forcePrintNextFrame = true;
						forceClearNextFrame = true;
					}

				}

				if(controllerPtr != nullptr && controllerPtr->isKeyboardEnabled())
				{
					wattron(mainWindow, A_REVERSE);
					mvwprintw(mainWindow, printYCoord, 0, "ncurses input disabled until keyboard controls disabled");
					wattroff(mainWindow, A_REVERSE);
					++printYCoord;
				}

				if(quitButtonPressed)
				{
					mvwprintw(mainWindow, printYCoord, 0, "are you sure you want to quit? press 'y' to confirm quit");
				} else
				{
					mvwprintw(mainWindow, printYCoord, 0, "press 'q' to quit                                       ");
				}
				mvwprintw(mainWindow, ++printYCoord, 0, "press 'R' to swap controllerType");
				mvwprintw(mainWindow, ++printYCoord, 0, "press 'C' to change controller colors");
				mvwprintw(mainWindow, ++printYCoord, 0, "press '`' to toggle keyboard controls");

				if(controllerPtr == nullptr)
				{
					mvwprintw(mainWindow, ++printYCoord, 0, "choose controller:");
					mvwprintw(mainWindow, ++printYCoord, 0, "1. ProController");
					mvwprintw(mainWindow, ++printYCoord, 0, "2. LeftJoycon");
					mvwprintw(mainWindow, ++printYCoord, 0, "3. RightJoycon");
					if(testingMode)
					{
						if(input == '1' || input == '2' || input == '3')
						{
							messageQueue.queueMessage(std::format("{} you're in testing mode. Will not create controller", printPrefix));
						}
					} else
					{
						if(input == '1')
						{
							controllerPtr = std::make_unique<Controller>(ControllerType::ProController);
						} else if(input == '2')
						{
							controllerPtr = std::make_unique<Controller>(ControllerType::LeftJoycon);
						} else if(input == '3')
						{
							controllerPtr = std::make_unique<Controller>(ControllerType::RightJoycon);
						}
					}

					if(controllerPtr != nullptr)
					{
						controllerPtr->setBodyColor(bodyColor);
						controllerPtr->setButtonsColor(buttonsColor);
						controllerPtr->setLeftGripColor(leftGripColor);
						controllerPtr->setRightGripColor(rightGripColor);
						initColors
						(
							bodyColor,
							buttonsColor,
							leftGripColor,
							rightGripColor
						);
						forcePrintNextFrame = true;
					}
				} else
				{
					printYCoord += printControllerAsciiArt(*controllerPtr, mainWindow, ++printYCoord, 0);
					ControllerType controllerType = controllerPtr->getControllerType();
					if(controllerType == ControllerType::ProController)
					{
						mvwprintw(mainWindow, ++printYCoord, 0, "ControllerType: ProController");
					} else if(controllerType == ControllerType::LeftJoycon)
					{
						mvwprintw(mainWindow, ++printYCoord, 0, "ControllerType: LeftJoycon   ");
					} else
					{
						mvwprintw(mainWindow, ++printYCoord, 0, "ControllerType: RightJoycon  ");
					}
					mvwprintw(mainWindow, ++printYCoord, 0, "toggled buttons: %s", controllerPtr->getControllerButtonJoystickStates().xboxButtonToggleShowPlusMinusOtherwiseHomeCapture ? "plus minus  " : "home capture");
					mvwprintw(mainWindow, ++printYCoord, 0, "isConnecting: %s", controllerPtr->isConnecting() ? "true " : "false");
					mvwprintw(mainWindow, ++printYCoord, 0, "isConnected: %s", controllerPtr->isConnected() ? "true " : "false");
					mvwprintw(mainWindow, ++printYCoord, 0, "isPairing: %s", controllerPtr->isPairing() ? "true " : "false");
					mvwprintw(mainWindow, ++printYCoord, 0, "isPaired: %s", controllerPtr->isPaired() ? "true " : "false");
					mvwprintw(mainWindow, ++printYCoord, 0, "isKeyboardEnabled: %s", controllerPtr->isKeyboardEnabled() ? "true " : "false");
				}
			}
			wrefresh(mainWindow);
		}

		std::optional<std::string> nextMessage = messageQueue.getNextMessage();
		if(nextMessage.has_value())
		{
			wprintw(messagesWindow, "%s\n", nextMessage.value().c_str());
			wrefresh(messagesWindow);
		}
	}

	delwin(mainWindow);
	delwin(messagesWindow);
	endwin();

	std::optional<std::string> nextMessage = messageQueue.getNextMessage();
	while(nextMessage.has_value())
	{
		std::println("{}", nextMessage.value());
		nextMessage = messageQueue.getNextMessage();
	}

	std::println("{} done.", printPrefix);
	return 0;
}
