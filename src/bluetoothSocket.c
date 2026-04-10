#include "bluetoothSocket.h"

#include <bluetooth/bluetooth.h>
#include <bluetooth/hci.h>
#include <bluetooth/hci_lib.h>
#include <bluetooth/l2cap.h>
#include <bluetooth/sdp.h>
#include <bluetooth/sdp_lib.h>
#include <sys/socket.h>
#include <unistd.h>
#include <stdlib.h>
#include <errno.h>

//thank you "https://youtu.be/XXfdzwEsxFk?si=BZilPyadxkx_IYV_" for helping me start on sockets and what not, Tuesday, March 17, 2026, 08:40:33

bdaddr_t getLocalMac()
{
	bdaddr_t localMac;
	hci_devba(0, &localMac);
	return localMac;
}

struct L2capFileDescriptors getBluetoothL2capSocketFileDescriptors(int timeoutSeconds, int timeoutMicroseconds, const char* switchAddress)
{
	const int controlSocketPSM = 17;
	const int interruptSocketPSM = 19;

	struct L2capFileDescriptors l2capFDs;

	l2capFDs.controlSocket = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_L2CAP);
	l2capFDs.interruptSocket = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_L2CAP);

	if(l2capFDs.controlSocket < 0 || l2capFDs.interruptSocket < 0)
	{
		perror("failed to create controlSocket or interruptSocket");
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		l2capFDs.controlSocketConnection = -1;
		l2capFDs.interruptSocketConnection = -1;
		return l2capFDs;
	}

	bdaddr_t targetMac;
	if(switchAddress != nullptr)
	{
		str2ba(switchAddress, &targetMac);
	} else
	{
		targetMac = getLocalMac();
	}

	struct sockaddr_l2 controlSocketAddr;
	memset(&controlSocketAddr, 0, sizeof(controlSocketAddr));
	controlSocketAddr.l2_family = AF_BLUETOOTH;
	bacpy(&controlSocketAddr.l2_bdaddr, &targetMac);
	controlSocketAddr.l2_psm = htobs(controlSocketPSM);
	controlSocketAddr.l2_bdaddr_type = BDADDR_BREDR;

	struct sockaddr_l2 interruptSocketAddr;
	memset(&interruptSocketAddr, 0, sizeof(interruptSocketAddr));
	interruptSocketAddr.l2_family = AF_BLUETOOTH;
	bacpy(&interruptSocketAddr.l2_bdaddr, &targetMac);
	interruptSocketAddr.l2_psm = htobs(interruptSocketPSM);
	interruptSocketAddr.l2_bdaddr_type = BDADDR_BREDR;

	if(switchAddress != nullptr)
	{
		if(connect(l2capFDs.controlSocket, (struct sockaddr*)&controlSocketAddr, sizeof(controlSocketAddr)) < 0)
		{
			close(l2capFDs.controlSocket);
			close(l2capFDs.interruptSocket);
			l2capFDs.controlSocket = -1;
			l2capFDs.interruptSocket = -1;
			l2capFDs.controlSocketConnection = -1;
			l2capFDs.interruptSocketConnection = -1;
			perror("failed to connect control socket to switch");
			return l2capFDs;
		} else
		{
			//fix this later. like, what the heck is even happening here. Thursday, April 09, 2026, 23:13:01
			l2capFDs.controlSocketConnection = l2capFDs.controlSocket;
		}
		if(connect(l2capFDs.interruptSocket, (struct sockaddr*)&interruptSocketAddr, sizeof(interruptSocketAddr)) < 0)
		{
			close(l2capFDs.controlSocket);
			close(l2capFDs.interruptSocket);
			l2capFDs.controlSocket = -1;
			l2capFDs.interruptSocket = -1;
			l2capFDs.controlSocketConnection = -1;
			l2capFDs.interruptSocketConnection = -1;
			perror("failed to connect interrupt socket to switch");
			return l2capFDs;
		} else
		{
			l2capFDs.interruptSocketConnection = l2capFDs.interruptSocket;
		}
		return l2capFDs;
	} else
	{
		struct l2cap_options controlSocketL2capOptions;
		socklen_t controlSocketL2capOptionsLength = sizeof(controlSocketL2capOptions);
		getsockopt(l2capFDs.controlSocket, SOL_L2CAP, L2CAP_OPTIONS, &controlSocketL2capOptions, &controlSocketL2capOptionsLength);
		controlSocketL2capOptions.imtu = 64;
		controlSocketL2capOptions.omtu = 64;
		setsockopt(l2capFDs.controlSocket, SOL_L2CAP, L2CAP_OPTIONS, &controlSocketL2capOptions, controlSocketL2capOptionsLength);

		struct l2cap_options interruptSocketL2capOptions;
		socklen_t interruptSocketL2capOptionsLength = sizeof(interruptSocketL2capOptions);
		getsockopt(l2capFDs.interruptSocket, SOL_L2CAP, L2CAP_OPTIONS, &interruptSocketL2capOptions, &interruptSocketL2capOptionsLength);
		interruptSocketL2capOptions.imtu = 64;
		interruptSocketL2capOptions.omtu = 64;
		setsockopt(l2capFDs.interruptSocket, SOL_L2CAP, L2CAP_OPTIONS, &interruptSocketL2capOptions, interruptSocketL2capOptionsLength);

		int opt = 1;
		setsockopt(l2capFDs.controlSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
		setsockopt(l2capFDs.interruptSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
		setsockopt(l2capFDs.controlSocket, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
		setsockopt(l2capFDs.interruptSocket, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));

		if(bind(l2capFDs.controlSocket, (struct sockaddr*)&controlSocketAddr, sizeof(controlSocketAddr)) < 0)
		{
			perror("failed to bind controlSocket");
			close(l2capFDs.controlSocket);
			close(l2capFDs.interruptSocket);
			l2capFDs.controlSocket = -1;
			l2capFDs.interruptSocket = -1;
			l2capFDs.controlSocketConnection = -1;
			l2capFDs.interruptSocketConnection = -1;
			return l2capFDs;
		}

		if(bind(l2capFDs.interruptSocket, (struct sockaddr*)&interruptSocketAddr, sizeof(interruptSocketAddr)) < 0)
		{
			perror("failed to bind interruptSocket");
			close(l2capFDs.controlSocket);
			close(l2capFDs.interruptSocket);
			l2capFDs.controlSocket = -1;
			l2capFDs.interruptSocket = -1;
			l2capFDs.controlSocketConnection = -1;
			l2capFDs.interruptSocketConnection = -1;
			return l2capFDs;
		}

		listen(l2capFDs.controlSocket, 1);
		listen(l2capFDs.interruptSocket, 1);

		struct timeval timeoutValue;
		timeoutValue.tv_sec = timeoutSeconds; //seconds
		timeoutValue.tv_usec = timeoutMicroseconds; //microseconds
		setsockopt(l2capFDs.controlSocket, SOL_SOCKET, SO_RCVTIMEO, &timeoutValue, sizeof(timeoutValue));
		setsockopt(l2capFDs.interruptSocket, SOL_SOCKET, SO_RCVTIMEO, &timeoutValue, sizeof(timeoutValue));

		int firstFDAccepted = accept(l2capFDs.controlSocket, NULL, NULL);
		if(firstFDAccepted < 0)
		{
			close(l2capFDs.controlSocket);
			close(l2capFDs.interruptSocket);
			if(errno == EAGAIN || errno == EWOULDBLOCK)
			{
				perror("accept first FD timed-out");
			} else
			{
				perror("failed to accept first FD");
			}
			l2capFDs.controlSocket = -1;
			l2capFDs.interruptSocket = -1;
			l2capFDs.controlSocketConnection = -1;
			l2capFDs.interruptSocketConnection = -1;
			return l2capFDs;
		}
		printf("accepted first FD\n");

		int secondFDAccepted = accept(l2capFDs.interruptSocket, NULL, NULL);
		if(secondFDAccepted < 0)
		{
			close(l2capFDs.controlSocket);
			close(l2capFDs.interruptSocket);
			close(firstFDAccepted);
			if(errno == EAGAIN || errno == EWOULDBLOCK)
			{
				perror("accept second FD timed-out");
			} else
			{
				perror("failed to accept second FD");
			}
			l2capFDs.controlSocket = -1;
			l2capFDs.interruptSocket = -1;
			l2capFDs.controlSocketConnection = -1;
			l2capFDs.interruptSocketConnection = -1;
			return l2capFDs;
		}
		printf("accepted second FD\n");

		struct sockaddr_l2 firstFDAddr;
		socklen_t firstFDAddrLength = sizeof(firstFDAddr);
		getpeername(firstFDAccepted, (struct sockaddr*)&firstFDAddr, &firstFDAddrLength);
		int firstPSM = btohs(firstFDAddr.l2_psm);

		if(firstPSM == controlSocketPSM)
		{
			l2capFDs.controlSocketConnection = firstFDAccepted;
			l2capFDs.interruptSocketConnection = secondFDAccepted;
		} else
		{
			l2capFDs.controlSocketConnection = secondFDAccepted;
			l2capFDs.interruptSocketConnection = firstFDAccepted;
		}
		printf("done accepting sockets\n");
	}

	return l2capFDs;
}
