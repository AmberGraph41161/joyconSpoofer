#ifndef BLUETOOTHSOCKET_H
#define BLUETOOTHSOCKET_H

#ifdef __cplusplus
extern "C" {
#endif

struct L2capFileDescriptors
{
	int controlSocket;
	int interruptSocket;
	int controlSocketConnection;
	int interruptSocketConnection;
};

struct L2capFileDescriptors getBluetoothL2capSocketFileDescriptors();

#ifdef __cplusplus
}
#endif

#endif //BLUETOOTHSOCKET_H
