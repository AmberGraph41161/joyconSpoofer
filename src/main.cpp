#include <clocale>
#include <print>
#include <cstdlib>

#include <cursesw.h>
#include <curses.h>
#include <unistd.h>
#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>

#include <sdbus-c++/sdbus-c++.h>

#include "MessageQueue.hpp"
#include "Controller.hpp"

#define bodyColorId 21
#define buttonsColorId 22
#define leftGripColorId 23
#define rightGripColorId 24
#define playerLightColorId 25
#define bodyColorPairId 1
#define buttonsColorPairId 2
#define leftGripColorPairId 3
#define rightGripColorPairId 4
#define playerLightColorPairId 5

#define controllerAsciiArtHeight 11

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
		attron(COLOR_PAIR(bodyColorPairId));
		mvwaddwstr(window, startY + y, startX, controllerAsciiArt.at(y).c_str());
		attroff(COLOR_PAIR(bodyColorPairId));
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
	init_color(buttonsColorId, buttonsColorR, buttonsColorG, buttonsColorB);
	init_color(leftGripColorId, leftGripColorR, leftGripColorG, leftGripColorB);
	init_color(rightGripColorId, rightGripColorR, rightGripColorG, rightGripColorB);
	init_color(playerLightColorId, 0, 1000, 0);
	init_pair(bodyColorPairId, bodyColorId, backgroundColor);
	init_pair(buttonsColorPairId, buttonsColorId, backgroundColor);
	init_pair(leftGripColorPairId, leftGripColorId, backgroundColor);
	init_pair(rightGripColorPairId, rightGripColorId, backgroundColor);
	init_pair(playerLightColorPairId, playerLightColorId, backgroundColor);
}

int main()
{
	const std::string printPrefix = "[joyconspoofer]";
	if(geteuid() != 0)
	{
		std::println(stderr, "{} must be run as root!", printPrefix);
		exit(EXIT_FAILURE);
	}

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

	MessageQueue& messageQueue = MessageQueue::getInstance();
	std::unique_ptr<Controller> controllerPtr;

	int screenHeight;
	int screenWidth;
	getmaxyx(stdscr, screenHeight, screenWidth);

	int messagesWindowHeight = screenHeight;
	int messagesWindowWidth = screenWidth / 2;
	int messagesWindowY = 0;
	int messagesWindowX = screenWidth / 2;
	WINDOW* messagesWindow = newwin(messagesWindowHeight, messagesWindowWidth, messagesWindowY, messagesWindowX);
	scrollok(messagesWindow, true);

	int input = ' ';
	int getchTimeoutMilliseconds = 15;
	timeout(getchTimeoutMilliseconds);
	bool forcePrintNextFrame = true;
	bool quitButtonPressed = false;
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
			forcePrintNextFrame = false;

			int printYCoord = 0;
			if(input == KEY_RESIZE)
			{
				getmaxyx(stdscr, screenHeight, screenWidth);
				messagesWindowHeight = screenHeight;
				messagesWindowWidth = screenWidth / 2;
				messagesWindowY = 0;
				messagesWindowX = screenWidth / 2;
				wresize(messagesWindow, messagesWindowHeight, messagesWindowWidth);
				mvwin(messagesWindow, messagesWindowY, messagesWindowX);
			}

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
				clear();
			}

			if(quitButtonPressed)
			{
				mvwprintw(stdscr, printYCoord, 0, "are you sure you want to quit? press 'y' to confirm quit");
			} else
			{
				mvwprintw(stdscr, printYCoord, 0, "press 'q' to quit                                       ");
			}
			mvwprintw(stdscr, ++printYCoord, 0, "press 'R' to swap controllerType");

			if(controllerPtr == nullptr)
			{
				mvwprintw(stdscr, ++printYCoord, 0, "choose controller:");
				mvwprintw(stdscr, ++printYCoord, 0, "1. ProController");
				mvwprintw(stdscr, ++printYCoord, 0, "2. LeftJoycon");
				mvwprintw(stdscr, ++printYCoord, 0, "3. RightJoycon");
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

				if(controllerPtr != nullptr)
				{
					initColors
					(
						controllerPtr->getBodyColor(),
						controllerPtr->getButtonsColor(),
						controllerPtr->getLeftGripColor(),
						controllerPtr->getRightGripColor()
					);
					forcePrintNextFrame = true;
				}
			} else
			{
				printYCoord += printControllerAsciiArt(*controllerPtr, stdscr, ++printYCoord, 0);
				ControllerType controllerType = controllerPtr->getControllerType();
				if(controllerType == ControllerType::ProController)
				{
					mvwprintw(stdscr, ++printYCoord, 0, "ControllerType: ProController");
				} else if(controllerType == ControllerType::LeftJoycon)
				{
					mvwprintw(stdscr, ++printYCoord, 0, "ControllerType: LeftJoycon   ");
				} else
				{
					mvwprintw(stdscr, ++printYCoord, 0, "ControllerType: RightJoycon  ");
				}
				mvwprintw(stdscr, ++printYCoord, 0, "toggled buttons: %s", controllerPtr->getControllerButtonJoystickStates().xboxButtonToggleShowPlusMinusOtherwiseHomeCapture ? "plus minus  " : "home capture");
				mvwprintw(stdscr, ++printYCoord, 0, "isConnecting: %s", controllerPtr->isConnecting() ? "true " : "false");
				mvwprintw(stdscr, ++printYCoord, 0, "isConnected: %s", controllerPtr->isConnected() ? "true " : "false");
				mvwprintw(stdscr, ++printYCoord, 0, "isPairing: %s", controllerPtr->isPairing() ? "true " : "false");
				mvwprintw(stdscr, ++printYCoord, 0, "isPaired: %s", controllerPtr->isPaired() ? "true " : "false");
			}
			refresh();
		}

		std::optional<std::string> nextMessage = messageQueue.getNextMessage();
		if(nextMessage.has_value())
		{
			wprintw(messagesWindow, "%s\n", nextMessage.value().c_str());
			wrefresh(messagesWindow);
		}
	}

	delwin(messagesWindow);
	endwin();

	std::println("{} done.", printPrefix);
	return 0;
}
