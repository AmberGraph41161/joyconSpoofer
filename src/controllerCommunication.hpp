#ifndef CONTROLLERCOMMUNICATION_HPP
#define CONTROLLERCOMMUNICATION_HPP

#include "bluetoothSocket.h"

#include <atomic>

void controllerCommunicationLoop(std::atomic<bool>& loopShouldRun, L2capFileDescriptors l2capFDs);

#endif //CONTROLLERCOMMUNICATION_HPP
