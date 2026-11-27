#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>

constexpr int WIFI_CHANNEL = 1;

// Controller MAC Address: 70:4B:CA:03:51:24
// Rover MAC Address: 58:2A:BD:D3:02:94
uint8_t roverAddress[6] = {
    0x58, 0x2A, 0xBD, 0xD3, 0x02, 0x94
};

// I know we haven't established callback from the reciever to verity true connection.
bool connectionReady = false;



void setup() {
    Serial.begin(115200);

    WiFi.mode(WIFI_STA);

    esp_err_t status = esp_wifi_set_channel(
        WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE
    );

    if (status != ESP_OK) {
        Serial.println("Channel configuration failed!");
        return;
    }

    status = esp_now_init();

    if (status != ESP_OK) {
        Serial.println("ESP-NOW initialization failed!");
        return;
    }

    // MAC Address Retrieval
    uint8_t mac[6];

    if (esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK) {
        Serial.printf("MAC: " MACSTR "\n", MAC2STR(mac));
    }
    else {
        Serial.println("MAC address retrieval failed!"); 
    }

    esp_now_peer_info_t rover{};
    
    memcpy(rover.peer_addr, roverAddress, sizeof(roverAddress));
    rover.channel = WIFI_CHANNEL;
    rover.ifidx = WIFI_IF_STA;
    rover.encrypt = false;

    esp_err_t peer = esp_now_add_peer(&rover);
    if (peer != ESP_OK) {
        Serial.println("Failed to add peer!");
        return;
    } 
    else {
        connectionReady = true;
        Serial.println("Peer successfully added!");

    }

    Serial.println("Controller initialized!");

}

void loop() {
    if (!connectionReady) {
        return;
    }


    uint8_t msg = 42;
    if (Serial.available() > 0) {
        char input = Serial.read();

        switch (input) {
            case 't':
                esp_err_t transmission = esp_now_send(
                    roverAddress,
                    &msg,
                    sizeof(msg)
                );
                    if (transmission == ESP_OK) {
                        Serial.println("Transmission requested!");
                    }
                    else {
                        Serial.println("Transmission request failed!");
                    }
                break;
        }
    }
    // Transmit the byte to the rover.

    // Check the transmission return status.

    // Print an appropriate status message.
}