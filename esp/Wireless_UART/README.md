# Wireless UART

This project was developed for the University of Michigan's EECS 373 class. It uses a XIAO ESP32C6 module to create a wireless UART connection between 2 or more MCUs. The project is designed to be easy to setup and use. This project could be used with other ESP32s but has only been tested on the ESP32C6.

## What is needed to flash a device:
- Arduino IDE
- Install esp32 boards using Arduino's board manager (https://github.com/espressif/arduino-esp32)
- Install the SimpleCLI library in Arduino (https://github.com/spacehuhntech/SimpleCLI)

## Basics
#### ESPNow
The wireless is implemented using ESPNow which uses WiFi. ESPNow does not need an access point to work, the two or more ESP32s can talk directly to each other. 
#### UART
There are 2 serial interfaces on the ESP32C6 that we will be working with. One is connected to pins D6(TX) and D7(RX). This interface will be the UART data that is transmitted wirelessly. If you have 2 of these devices, if UART data is sent to the RX pin of Device 1, it will be wirelessly transmitted to Device 2 which will then output the data on its TX pin. The data is bidirectional. 

The second serial interface is provided via the USB port. This interface is used for debug messages and to configure the device via its command line interface. 

## Using the Command Line Interface
Once the device is flashed, you can connect to the USB port and open up the com port at 115200 baud. Sending "help" will list out all the available commands. Many of the commands are used to set the various parameters. Sending "stat" will list out the current values for all the different parameters. Below are a list of the various parameters and how you should use them.
#### Sending and receiving text
Set the USB serial monitor to send a newline, then enter `send Hello from wand 1`. The newline submits the command. The command sends up to 1469 bytes of text to the configured peer or broadcast address.

The receiving board prints `RX: Hello from wand 1` on its USB console and also outputs the original bytes on D6/TX. The console echoes each packet containing only printable ASCII, tabs, or line endings, including text that arrived from another board's physical UART.

Run `stat` on both boards if the receiver shows no text. Check that both channel values match and that the sender's peer is either the receiver's MAC address or `FF:FF:FF:FF:FF:FF` for broadcast. The receiver's packet counters show whether it accepted a packet or discarded it due to a sub-channel mismatch. The sender reports the ESP-NOW send result. A successful unicast send confirms a radio acknowledgment. Broadcast sends have no receiver acknowledgment.

#### WiFi Channel
This is the wifi channel that will be used to send and receive the ESPNow data packets. All devices need to be on the same channel in order to talk to each other. You might want to change this channel from the default (1) if that channel is congested. Possible channels are 1 - 11. Some channels overlap with the exception of channel 1, 6, and 11. You can change the channel by using the "channel" command followed by the channel number. 
#### Sub Channel
The sub-channel is a 1-byte header that filters out all other ESPNow messages on the same WiFi Channel. All devices need to be on the same sub-channel in order to talk to each other. You can configure the sub-channel to any number between 0 and 255. You can change the sub-channel by using the "subchannel" command followed by the sub-channel number.
#### UART Baudrate
This is the baudrate for the D6(TX) and D7(RX) pins. Change by sending the command "uartbaud" followed by the baudrate.
#### Debug Baudrate
This is the baudrate for the USB com port. Change by sending the command "debugbaud" followed by the baudrate.
#### MAC Address
Each device has a unique MAC address. It is a string of 6 bytes usually represented in this hex format: 01:23:45:67:89:AB. You will need this MAC address if you want to implement the peers functionality explained below.
#### Broadcast vs Peer Mode
By default, the devices are in broadcast mode. The peer MAC address is set to FF:FF:FF:FF:FF:FF to enter this mode. When in broadcast mode, if a message is sent by 1 device, all other devices on that Wifi channel and sub channel will receive the message. In broadcast mode there is no acknowledgment, so transmitting devices will not know if the receiving device have actually received the message. Peer mode implements this acknowledgement, but the transmitter is now limited to sending messages to only one receiver.
#### Setting up peer mode
To set up peer mode you first need to read the MAC address of the receiving device by running the "stat" command. Then run the "peer" command on the transmitting device followed by the MAC address of the receiving device. Now any transmissions from the transmitting device will only be received by the configured peer. In peer mode it is less likely for packets to be dropped since there is an acknoledgement and retry mechanism.

## High Speed UART
I have tested these devices and it seems under ideal conditions the maximum continuous data throughput is sustainable up to 3 million baud. Going above this will start to introduce dropped packets and corrupted data. Keep in mind this is if you are sending the data continuously. If your packet sizes are smaller(<1470 bytes) and spaced out, you could likely increase the baud rates up to 5 million baud without any issues. Peer mode is recommended for continuous streams as it will reduce the number of dropped packets. If data loss or corruption is unacceptable for your application, you should implement your own acknowledgement and CRC. 
