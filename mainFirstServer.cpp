#include <Arduino.h>
#include <WiFi.h>

#define MAX_COUNT 11

const char *ssid = "New and free WiFI";
const char *password = "12341234";

WiFiServer server(80);

String header;
// put function declarations here:

int myFunction();

int int_counter = 0;

void setup()
{
  // put your setup code here, to run once:
  Serial.begin(115200);
  delay(1000);
  Serial.println("ESP up and running");

  WiFi.softAP(ssid, password);
  IPAddress IP = WiFi.softAPIP();
  Serial.println("Wifi up and running");
  Serial.print("IP address is: ");
  Serial.println(IP);  server.begin();
}

void loop()
{
  // put your main code here, to run repeatedly:
  int tmp_int = myFunction();
  Serial.println(tmp_int);
  delay(1000);

  WiFiClient client = server.available();

  if (client){
    Serial.println("New Client");
    String currentLine = "";
    while(client.connected()){
      if (client.available()){
        char c = client.read();
        Serial.write(c);
        header += c;
        if (c == '\n') {                    // if the byte is a newline character
          // if the current line is blank, you got two newline characters in a row.
          // that's the end of the client HTTP request, so send a response:
          if (currentLine.length() == 0) {
            // HTTP headers always start with a response code (e.g. HTTP/1.1 200 OK)
            // and a content-type so the client knows what's coming, then a blank line:
            client.println("HTTP/1.1 200 OK");
            client.println("Content-type:text/html");
            client.println("Connection: close");
            client.println();
            
            // turns the GPIOs on and off
            if (header.indexOf("GET /26/on") >= 0) {
              Serial.println("GPIO 26 on");
            } else if (header.indexOf("GET /26/off") >= 0) {
              Serial.println("GPIO 26 off");
            } else if (header.indexOf("GET /27/on") >= 0) {
              Serial.println("GPIO 27 on");
            } else if (header.indexOf("GET /27/off") >= 0) {
              Serial.println("GPIO 27 off");
            }
            
            // Display the HTML web page
            client.println("<!DOCTYPE html><html>");
            client.println("<head><meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">");
            client.println("<link rel=\"icon\" href=\"data:,\">");
            // CSS to style the on/off buttons 
            // Feel free to change the background-color and font-size attributes to fit your preferences
            client.println("<style>html { font-family: Helvetica; display: inline-block; margin: 0px auto; text-align: center;}");
            client.println(".button { background-color: #4CAF50; border: none; color: white; padding: 16px 40px;");
            client.println("text-decoration: none; font-size: 30px; margin: 2px; cursor: pointer;}");
            client.println(".button2 {background-color: #555555;}</style></head>");
            
            // Web Page Heading
            client.println("<body><h1>ESP32 Web Server</h1>");
            
            // Display current state, and ON/OFF buttons for GPIO 26  
            client.println("<p>GPIO 26 - State something </p>");
            client.println("<p><a href=\"/26/on\"><button class=\"button\">ON</button></a></p>");
               
            // Display current state, and ON/OFF buttons for GPIO 27  
            client.println("<p>GPIO 27 - State output27State </p>");
            // If the output27State is off, it displays the ON button   
            client.println("<p><a href=\"/27/on\"><button class=\"button\">ON</button></a></p>");
            client.println("</body></html>");
            
            // The HTTP response ends with another blank line
            client.println();
            // Break out of the while loop
            break;
          } else { // if you got a newline, then clear currentLine
            currentLine = "";
          }
        } else if (c != '\r') {  // if you got anything else but a carriage return character,
          currentLine += c;      // add it to the end of the currentLine
        }
      }
    }
    // Clear the header variable
    header = "";
    // Close the connection
    client.stop();
    Serial.println("Client disconnected.");
    Serial.println("");
  }
}

// put function definitions here:
int myFunction()
{
  int_counter++;
  if (int_counter > MAX_COUNT)
    int_counter = 0;
  return int_counter;
}