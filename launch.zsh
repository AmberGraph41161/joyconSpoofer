#!/bin/zsh

if [ $# -gt 0 ]; then
	echo "[$0] launching in test mode"
	echo "[$0] will not disable bluetooth or do anything sudo related"
	echo "[$0] running joyconSpoofer"
	./build/joyconSpoofer "$@"
	echo "[$0] nothing to clean up"
	echo "[$0] done!"
	exit
fi

echo "[$0] are you sure you want to continue?"
echo "[$0] this will do things like disable bluetooth and change your bluetooth MAC"
echo "[$0] type \"YES\" to continue"
echo -n "> "
read IAmSureIWantToContinue
if [ "$IAmSureIWantToContinue" != "YES" ]; then
	echo "[$0] aborting!"
	exit
fi

randomHex()
{
	chars='A
B
C
D
E
F
1
2
3
4
5
6
7
8
9
0'
	echo "$(echo $chars | shuf | sed '2,$d')$(echo $chars | shuf | sed '2,$d')"
}

echo "[$0] disabling bluetooth"
sudo systemctl disable --now bluetooth
while [ $(pidof bluetoothd) ]; do
	sleep 1
done

echo "[$0] enabling bluetooth with no plugins"
sudo /usr/lib/bluetooth/bluetoothd -P '*' &
while [ ! $(pidof bluetoothd) ]; do
	sleep 1
done

echo "[$0] grabbing current MAC address"
currentMac="$(btmgmt info | grep 'addr' | awk '{ print $2 }' | sed '2,$d')"
echo "$currentMac $(date)" >> resources/bluetoothMacHistory.txt
echo "[$0] current MAC: $currentMac"

echo "[$0] turning off bluetooth power"
bluetoothctl power off

#COMMON NINTENDO MAC PREFIXES
#nintendoMacPrefix='98:B6:E9'
#nintendoMacPrefix='7C:BB:8A'
#nintendoMacPrefix='A8:5C:2C'
#nintendoMacPrefix='00:09:BF'
#nintendoMacPrefix='94:58:CB'
nintendoMacPrefix='BC:CE:25'
bluetoothAdapterMacs="$(sudo ls /var/lib/bluetooth/)"
echo "[$0] setting bluetooth controller to random Nintendo MAC address"
if [ $(echo $bluetoothAdapterMacs | grep "$nintendoMacPrefix") ]; then
	randomMac=$(echo $bluetoothAdapterMacs | grep "$nintendoMacPrefix" | sed 's:.*/::')
	echo "[$0] found previously generated random Nintendo MAC address: $randomMac"
else
	randomMac="$nintendoMacPrefix:$(randomHex):$(randomHex):$(randomHex)"
	echo "[$0] generated random Nintendo MAC address: $randomMac"
fi
echo "$randomMac $(date)" >> resources/bluetoothMacHistory.txt
sudo btmgmt public-addr "$randomMac"

sleepThisManySecondsToLetThingsCatchUp=1
echo "[$0] sleeping $sleepThisManySecondsToLetThingsCatchUp seconds to let things catch up as a hack..."
for i in {1..$sleepThisManySecondsToLetThingsCatchUp}; do
	echo "$i Mississippi..."
	sleep 1
done

echo "[$0] running joyconSpoofer"
sudo ./build/joyconSpoofer "$@"

echo "[$0] killing bluetooth with no plugins instance"
sudo killall bluetoothd
while [ $(pidof bluetoothd) ]; do
	sleep 1
done

echo "[$0] resetting bluetooth controller to previous MAC address: $currentMac"
echo "$currentMac $(date)" >> resources/bluetoothMacHistory.txt
sudo btmgmt public-addr "$currentMac"

echo "[$0] starting regular bluetooth systemd service"
sudo systemctl enable --now bluetooth

echo "[$0] sleeping 1 second to make sure you don't relaunch script too fast and cause issues"
sleep 1

echo "[$0] done!"
