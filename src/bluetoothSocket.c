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

#include "MessageQueue.hpp"

//thank you "https://youtu.be/XXfdzwEsxFk?si=BZilPyadxkx_IYV_" for helping me start on sockets and what not, Tuesday, March 17, 2026, 08:40:33

bdaddr_t getLocalMac()
{
	bdaddr_t localMac;
	hci_devba(0, &localMac);
	return localMac;
}

struct L2capFileDescriptors acceptL2capSockets(int timeoutSeconds, int timeoutMicroseconds)
{
	const int controlSocketPSM = 17;
	const int interruptSocketPSM = 19;

	struct L2capFileDescriptors l2capFDs;
	l2capFDs.controlSocket = 0;
	l2capFDs.interruptSocket = 0;

	int controlSocketListener = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_L2CAP);
	int interruptSocketListener = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_L2CAP);

	if(l2capFDs.controlSocket < 0 || l2capFDs.interruptSocket < 0)
	{
		queueMessage("failed to create controlSocket or interruptSocket");
		queueMessage(strerror(errno));
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		return l2capFDs;
	}

	bdaddr_t localMac = getLocalMac();

	struct sockaddr_l2 controlSocketAddr;
	memset(&controlSocketAddr, 0, sizeof(controlSocketAddr));
	controlSocketAddr.l2_family = AF_BLUETOOTH;
	bacpy(&controlSocketAddr.l2_bdaddr, &localMac);
	controlSocketAddr.l2_psm = htobs(controlSocketPSM);
	controlSocketAddr.l2_bdaddr_type = BDADDR_BREDR;

	struct sockaddr_l2 interruptSocketAddr;
	memset(&interruptSocketAddr, 0, sizeof(interruptSocketAddr));
	interruptSocketAddr.l2_family = AF_BLUETOOTH;
	bacpy(&interruptSocketAddr.l2_bdaddr, &localMac);
	interruptSocketAddr.l2_psm = htobs(interruptSocketPSM);
	interruptSocketAddr.l2_bdaddr_type = BDADDR_BREDR;

	struct l2cap_options controlSocketL2capOptions;
	socklen_t controlSocketL2capOptionsLength = sizeof(controlSocketL2capOptions);
	getsockopt(controlSocketListener, SOL_L2CAP, L2CAP_OPTIONS, &controlSocketL2capOptions, &controlSocketL2capOptionsLength);
	controlSocketL2capOptions.imtu = 64;
	controlSocketL2capOptions.omtu = 64;
	setsockopt(controlSocketListener, SOL_L2CAP, L2CAP_OPTIONS, &controlSocketL2capOptions, controlSocketL2capOptionsLength);

	struct l2cap_options interruptSocketL2capOptions;
	socklen_t interruptSocketL2capOptionsLength = sizeof(interruptSocketL2capOptions);
	getsockopt(interruptSocketListener, SOL_L2CAP, L2CAP_OPTIONS, &interruptSocketL2capOptions, &interruptSocketL2capOptionsLength);
	interruptSocketL2capOptions.imtu = 64;
	interruptSocketL2capOptions.omtu = 64;
	setsockopt(interruptSocketListener, SOL_L2CAP, L2CAP_OPTIONS, &interruptSocketL2capOptions, interruptSocketL2capOptionsLength);

	int opt = 1;
	setsockopt(controlSocketListener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	setsockopt(interruptSocketListener, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	setsockopt(controlSocketListener, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));
	setsockopt(interruptSocketListener, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt));

	if(bind(controlSocketListener, (struct sockaddr*)&controlSocketAddr, sizeof(controlSocketAddr)) < 0)
	{
		queueMessage("failed to bind controlSocket");
		queueMessage(strerror(errno));
		close(controlSocketListener);
		close(interruptSocketListener);
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		return l2capFDs;
	}

	if(bind(interruptSocketListener, (struct sockaddr*)&interruptSocketAddr, sizeof(interruptSocketAddr)) < 0)
	{
		queueMessage("failed to bind interruptSocket");
		queueMessage(strerror(errno));
		close(controlSocketListener);
		close(interruptSocketListener);
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		return l2capFDs;
	}

	listen(controlSocketListener, 1);
	listen(interruptSocketListener, 1);

	struct timeval timeoutValue;
	timeoutValue.tv_sec = timeoutSeconds; //seconds
	timeoutValue.tv_usec = timeoutMicroseconds; //microseconds
	setsockopt(controlSocketListener, SOL_SOCKET, SO_RCVTIMEO, &timeoutValue, sizeof(timeoutValue));
	setsockopt(interruptSocketListener, SOL_SOCKET, SO_RCVTIMEO, &timeoutValue, sizeof(timeoutValue));

	int firstFDAccepted = accept(controlSocketListener, NULL, NULL);
	if(firstFDAccepted < 0)
	{
		close(controlSocketListener);
		close(interruptSocketListener);
		if(errno == EAGAIN || errno == EWOULDBLOCK)
		{
			queueMessage("accept first FD timed-out");
			queueMessage(strerror(errno));
		} else
		{
			queueMessage("failed to accept first FD");
			queueMessage(strerror(errno));
		}
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		return l2capFDs;
	}
	queueMessage("accepted first FD\n");

	int secondFDAccepted = accept(interruptSocketListener, NULL, NULL);
	if(secondFDAccepted < 0)
	{
		close(controlSocketListener);
		close(interruptSocketListener);
		close(firstFDAccepted);
		if(errno == EAGAIN || errno == EWOULDBLOCK)
		{
			queueMessage("accept second FD timed-out");
			queueMessage(strerror(errno));
		} else
		{
			queueMessage("failed to accept second FD");
			queueMessage(strerror(errno));
		}
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		return l2capFDs;
	}
	queueMessage("accepted second FD\n");

	struct sockaddr_l2 firstFDAddr;
	socklen_t firstFDAddrLength = sizeof(firstFDAddr);
	getpeername(firstFDAccepted, (struct sockaddr*)&firstFDAddr, &firstFDAddrLength);
	int firstPSM = btohs(firstFDAddr.l2_psm);

	if(firstPSM == controlSocketPSM)
	{
		l2capFDs.controlSocket = firstFDAccepted;
		l2capFDs.interruptSocket = secondFDAccepted;
	} else
	{
		l2capFDs.controlSocket = secondFDAccepted;
		l2capFDs.interruptSocket = firstFDAccepted;
	}
	queueMessage("done accepting sockets\n");
	return l2capFDs;
}

struct L2capFileDescriptors connectL2capSockets(int timeoutSeconds, int timeoutMicroseconds, const char* switchAddress)
{
	const int controlSocketPSM = 17;
	const int interruptSocketPSM = 19;

	struct L2capFileDescriptors l2capFDs;

	l2capFDs.controlSocket = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_L2CAP);
	l2capFDs.interruptSocket = socket(AF_BLUETOOTH, SOCK_SEQPACKET, BTPROTO_L2CAP);

	if(l2capFDs.controlSocket < 0 || l2capFDs.interruptSocket < 0)
	{
		queueMessage("failed to create controlSocket or interruptSocket");
		queueMessage(strerror(errno));
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		return l2capFDs;
	}

	struct timeval timeoutValue;
	timeoutValue.tv_sec = timeoutSeconds; //seconds
	timeoutValue.tv_usec = timeoutMicroseconds; //microseconds
	setsockopt(l2capFDs.controlSocket, SOL_SOCKET, SO_RCVTIMEO, &timeoutValue, sizeof(timeoutValue));
	setsockopt(l2capFDs.interruptSocket, SOL_SOCKET, SO_RCVTIMEO, &timeoutValue, sizeof(timeoutValue));

	bdaddr_t targetMac;
	if(str2ba(switchAddress, &targetMac) < 0)
	{
		queueMessage("invalid MAC address provided");
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		return l2capFDs;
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

	if(connect(l2capFDs.controlSocket, (struct sockaddr*)&controlSocketAddr, sizeof(controlSocketAddr)) < 0)
	{
		close(l2capFDs.controlSocket);
		close(l2capFDs.interruptSocket);
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		queueMessage("failed to connect control socket to switch");
		queueMessage(strerror(errno));
		return l2capFDs;
	}
	if(connect(l2capFDs.interruptSocket, (struct sockaddr*)&interruptSocketAddr, sizeof(interruptSocketAddr)) < 0)
	{
		close(l2capFDs.controlSocket);
		close(l2capFDs.interruptSocket);
		l2capFDs.controlSocket = -1;
		l2capFDs.interruptSocket = -1;
		queueMessage("failed to connect interrupt socket to switch");
		queueMessage(strerror(errno));
		return l2capFDs;
	}

	return l2capFDs;
}
