#ifndef BLUETOOTHSOCKET_H
#define BLUETOOTHSOCKET_H

#ifdef __cplusplus
extern "C" {
#endif

#include <bluetooth/bluetooth.h>

bdaddr_t getLocalMac();

struct L2capFileDescriptors
{
	int controlSocket;
	int interruptSocket;
};

struct L2capFileDescriptors acceptL2capSockets(int timeoutSeconds, int timeoutMicroseconds);
struct L2capFileDescriptors connectL2capSockets(int timeoutSeconds, int timeoutMicroseconds, const char* switchAddress);

#ifdef __cplusplus
}
#endif

#endif //BLUETOOTHSOCKET_H
