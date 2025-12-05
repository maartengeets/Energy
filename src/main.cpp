// including libraries
#include <Arduino.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include <WebServer.h>
#include <ArduinoMqttClient.h>
#include <HTTPClient.h>
#include "secrets.h"

#define ledR 14
#define ledY 27
#define ledG 33
#define buzz 18

// wificlient defierenen
WiFiClient wifiClient;
// mqtt client definieren
MqttClient mqttClient(wifiClient);

// functies declareren
void wifiConnect();
void mqttConnect();
String testDataGet(int count);
void testDataSelect(int count);
void ledLogica(int w);
void mqttSend(String msg);
String json(String jsonString,int count);
void prodDataSelect(int count);
String prodDataGet(int count);

void setup() {
    // Initialize serial communication at 9600 bits per second
    Serial.begin(115200);
    while(!Serial){
        ; // wacht voor de seriële poort verbinding wordt gemaakt
    }
    Serial.println("Begin programma");
    Serial.println("------------------");
    Serial.println("Begin Setup");
    Serial.println("------------------");

    // Set led to output
    pinMode(ledR, OUTPUT);
    pinMode(ledY, OUTPUT);
    pinMode(ledG, OUTPUT);

    // Set buzz to output
    pinMode(buzz,OUTPUT);

    // testing led's
    Serial.println("Testing leds.");
    digitalWrite(ledR, HIGH);
    delay(500);
    digitalWrite(ledR,LOW);

    digitalWrite(ledY, HIGH);
    delay(500);
    digitalWrite(ledY,LOW);

    digitalWrite(ledG, HIGH);
    delay(500);
    digitalWrite(ledG,LOW);

    // testing buzz
    Serial.println("Testing buzzer.");
    digitalWrite(buzz, HIGH);
    delay(500);
    digitalWrite(buzz,LOW);

    // Connecteren met wifi en mqtt
    wifiConnect();
    mqttConnect();

    Serial.println("------------------");
    Serial.println("Einde Setup");
    Serial.println("------------------");
    delay(5000);
}

void loop() {
    mqttClient.poll();
    int keuze = 0;
    Serial.println("Maak keuze: 1 = Test dat / 2 = Prod data!");
    while(keuze == 0){
        scanf("%d",&keuze);
    }
    Serial.printf("Keuze = %d\n", keuze);
    if(keuze == 1){
        for(int i = 0; i < testrecords; i++){
            testDataSelect(i);
            delay(500);
        }
    }
    else if (keuze == 2){
        HTTPClient http;
        String urlReset = "http://192.168.0.35:5001/api/energy/reset?dataset=prod&apikey=D3N6P7";
        http.begin(urlReset);
        Serial.println("Teller resetted!");
        http.end();

        for(int i = 0; i < actualrecords; i++){
            prodDataSelect(i);
            delay(5);
        }
    }
    else{
        Serial.printf("Keuze is niet 1 of 2!\n");
        delay(500);
    }
}

// functie om te verbinden met wifi
void wifiConnect(){
    // verbinden met wifi
    Serial.print("Proberen te connecteren tot het wifi netwerk SSD: ");
    Serial.println(SECRET_SSID);
    WiFi.begin( SECRET_SSID, SECRET_PASS ); // verbinden met de wifi
    while (WiFi.status() != WL_CONNECTED) { 
        // print . elke seconden zolang de wifi niet verbonden is
        Serial.print(".");
        delay(1000);
    }
    // Ip ophalen van ESP32
    String wifiadrr = WiFi.localIP().toString();

    Serial.println();
    Serial.print("Verbonden met de wifi op IP: ");
    Serial.println(wifiadrr);
    Serial.println();
}

// functie om te verbinden met mqtt broker
void mqttConnect(){
    // verbinden met mqtt broker
    Serial.print("Proberen te verbinden met de MQTT broker: ");
    Serial.println(BROKER);
    
    while (!mqttClient.connect(BROKER, PORT)) {
        Serial.print("MQTT verbinding mislukt! Fout code = ");
        Serial.println(mqttClient.connectError());
    }

    Serial.println("Verbonden met de broker!");
    Serial.println();

    Serial.print("Verbinden met topic: ");
    Serial.println(TOPIC);
    Serial.println();

    // subscribe op het topic
    mqttClient.subscribe(TOPIC);
}

String testDataGet(int count){
    Serial.println("==============");
    String payload = "";
    if (WiFi.status() == WL_CONNECTED) {
        HTTPClient http;
        String urlTest = "http://192.168.0.35:5001/api/energy?dataset=test&apikey=D3N6P7";
        http.begin(urlTest);

        int httpResponseCode = http.GET();
        if(httpResponseCode == 200) {
            payload = http.getString();
            Serial.printf("Record %d successfullt fetched\n",count);
        }
        else{
            Serial.printf("HTTP foutcode: %d\n", httpResponseCode);
        }
    
    }
    else{
        Serial.println("Wifi not connected!");
    }
    return payload;
}

void testDataSelect(int count){
    String data = "";
    data = testDataGet(count);
    if(data != ""){
        JsonDocument Doc;
        DeserializationError error = deserializeJson(Doc,data);

        String mqtt = "";

        if(!error){
            int power = Doc["active_power_w"];
            mqtt = json(data,count);

            mqttSend(mqtt);
            Serial.println("Record send to MQTT broker.");

            Serial.print("Power = ");
            Serial.println(power);
            // Led aansturen
            ledLogica(power);
            Serial.println("==============");
        }
    }
}

void ledLogica(int w){
    if (w < 300){
        digitalWrite(ledG,HIGH);
        digitalWrite(ledY,LOW);
        digitalWrite(ledR,LOW);
        digitalWrite(buzz,LOW);
        Serial.println("Power consumption is within GREEN limits.");
    }
    else if ((w >= 300) && (w < 500)){
        digitalWrite(ledG,LOW);
        digitalWrite(ledY,HIGH);
        digitalWrite(ledG,LOW);
        digitalWrite(buzz,LOW);
        Serial.println("Power consumption is within ORANGE limits.");
    }
    else if ((w >= 500) && (w < 800)){
        digitalWrite(ledG,LOW);
        digitalWrite(ledY,LOW);
        digitalWrite(ledG,HIGH);
        digitalWrite(buzz,LOW);
        Serial.println("Power consumption is within RED limits.");        
    }
    else{
        digitalWrite(ledG,LOW);
        digitalWrite(ledY,LOW);
        digitalWrite(ledG,LOW);
        digitalWrite(buzz,HIGH);
        Serial.println("Power consumption EXCEEDS RED limits! ALARM!");
    }
}

void mqttSend(String msg){
    mqttClient.beginMessage(TOPIC);
    mqttClient.print(msg.c_str());
    mqttClient.endMessage();
}

String json(String jsonString, int count){
    JsonDocument Send;
    JsonDocument Rec;
    String sendStr = "";

    // String time = "";
    float current_a = 0.0;
    int power = 0;
    float volt = 0.0;
    int power_avg = 0;
    // String montly_power_peak_time = "";
    int montly_power_peak = 0;

    DeserializationError error = deserializeJson(Rec,jsonString);

    if(!error){
        // time = Rec[(const char[100])"timestamp"];
        current_a = Rec["active_current_a"];
        power = Rec["active_power_w"];
        volt = Rec["active_voltage_l1_v"];
        power_avg = Rec["active_power_average_w"];
        // montly_power_peak_time = Rec["montly_power_peak_timestamp"];
        montly_power_peak = Rec["montly_power_peak_w"];

        // Send["time"] = time;
        Send["current_a"] = current_a;
        Send["power"] = power;
        Send["volt"] = volt;
        Send["power_avg"] = power_avg;
        // Send["montly_power_peak_time"] = montly_power_peak_time;
        Send["montly_power_peak"] = montly_power_peak;

        serializeJson(Send,sendStr);
        delay(1000);
        return sendStr;
    }
    else{
         Serial.printf("fout in deserialize");
    }
    return "";
}

void prodDataSelect(int count){
    String data = "";
    data = prodDataGet(count);

    if(data != ""){
        JsonDocument Doc;
        DeserializationError error = deserializeJson(Doc,data);

        String mqtt = "";

        if(!error){
            int power = Doc["active_power_w"];

            mqtt = json(data,count);

            mqttSend(mqtt);
            Serial.println("Record send to MQTT broker.");

            Serial.print("Power = ");
            Serial.println(power);
            // Led aansturen
            ledLogica(power);
            Serial.println("==============");
        }
    }
}

String prodDataGet(int count){
    Serial.println("==============");
    String payload = "";
    if (WiFi.status() == WL_CONNECTED) {
        HTTPClient http;
        String urlProd = "http://192.168.0.35:5001/api/energy/next?dataset=prod&apikey=D3N6P7";
        http.begin(urlProd);

        int httpResponseCode = http.GET();
        if(httpResponseCode == 200) {
            payload = http.getString();
            Serial.printf("Record %d successfullt fetched\n",count);
        }
        else{
            Serial.printf("HTTP foutcode: %d\n", httpResponseCode);
        }
    
    }
    else{
        Serial.println("Wifi not connected!");
    }
    return payload;
}