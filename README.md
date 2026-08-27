# joyconSpoofer
> spoof (emulate) Joycons over Bluetooth
>  
> really an emulator, but "spoofer" is more fun to say :)

## Some Screenshots
**Left Joycon**
![leftJoycon](md/leftJoycon.jpg)
**Right Joycon**
![rightJoycon](md/rightJoycon.jpg)
**Pro Controller**
![proController](md/proController.jpg)
**Pro Controller Grip Colors**
![changedControllerColors](md/changedControllerColors.jpg)
**Color Change Menu**
![colorsMenu](md/colorsMenu.jpg)

# Why?
> "I want to use my xbox controller to play on my switch"

Sibling got 2nd-hand switch, and 2 joycon pairs  
We play SSBU and Minecraft together  
:peepohappy:  
One day, one of the joycon pairs got stick drift  
Can't play SSBU or Minecraft with sibling anymore  
:sadge:  
Realize I have a nice xbox controller with hall-effect joysticks  
Realize I know C++  
"I could probably make this work"  
Couple months later: [joyconSpoofer](https://github.com/AmberGraph41161/joyconSpoofer)  

# Reinventing the wheel?
Projects such as the following exist
1. [joycontrol](https://github.com/mart1nro/joycontrol) by [mart1nro](https://github.com/mart1nro)
1. [joycontrol](https://github.com/Poohl/joycontrol) fork by [Poohl](https://github.com/mart1nro)
1. [nxbt](https://github.com/Brikwerk/nxbt) by [Brikwerk](https://github.com/Brikwerk)

So why bother reinventing the wheel?

I woke up one day and said:  
*"I don't want to run python on my system"*  
Yup. That's literally it. The project was born out of spite of python.

# Features
1. Spoof Left/Right Joycon
1. Spoof Pro Controller
1. Spoof Joycon/ProController button, body, and left/right grip colors
1. Keyboard support (control emulated Joycon with keyboard)
1. SDL3 controller support

# Building
## Prerequisites
Only works on Linux, since this takes advantage of the Bluez Bluetooth stack

**Required build tools:**
1. CMake
1. Make
1. gcc/clang (c++ compiler with support for c++23)

## Dependencies
1. bluez
1. bluez-utils
1. bluez-libs
1. libinput
1. SDL3
1. sdbus-cpp
1. ncursesw

On ArchLinux, you can install the dependencies with:
```sh
pacman -S bluez{-utils,-libs,} libinput SDL3 sdbus-cpp ncurses
```

## Clone repo
Clone the repo and `cd` into it
```sh
git clone https://github.com/AmberGraph41161/joyconSpoofer && cd joyconSpoofer
```

## Make
Make a build directory and run `cmake` and `make` commands as such:
```sh
mkdir build && cd build && cmake .. && make
```

## Run
`cd` back up 1 directory and `chmod` the launch script, then run said launch script
```sh
cd .. && chmod 700 launch.zsh && ./launch.zsh
```

To run in "test mode" (to check if binary was built correctly) run with any
number of args as such:
```sh
./launch.zsh anythingGoesHere
```
This will prevent the launch script or the binary from doing anything Bluetooth
or sudo related

# Thanks
Big thanks to my sibling allowing me to borrow their switch for hours at a time
to create this project.

This project was possible due to existing documentation from the following projects:
1. [joycontrol](https://github.com/mart1nro/joycontrol) by [mart1nro](https://github.com/mart1nro)
1. [joycontrol](https://github.com/Poohl/joycontrol) fork by [Poohl](https://github.com/mart1nro)
1. [nxbt](https://github.com/Brikwerk/nxbt) by [Brikwerk](https://github.com/Brikwerk), mostly the [Example Pairing Session.md](https://github.com/Brikwerk/nxbt/blob/master/docs/Example%20Pairing%20Session.md) file
1. [Nintendo_Switch_Reverse_Engineering](https://github.com/dekuNukem/Nintendo_Switch_Reverse_Engineering) by [dekuNukem](https://github.com/dekuNukem) for the joycon protocol
