#include <WiFi.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <iostream>
#include <vector>
#include <cmath>
#include <Stepper.h>
#include <ESP32Servo.h>
using namespace std;


#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET    -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

Servo myservo;

const int stepsPerRevolution = 2048; 
Stepper myStepper(stepsPerRevolution, 19, 5, 18, 25); //IN1, IN3, IN2, IN4

// Set the LCD address to 0x27 (or 0x3F depending on your module) for a 16x2 LCD
// LiquidCrystal_I2C lcd(0x27, 16, 2);

const char* ssid     = "your wifi ssid";    // Replace with your WiFi SSID
const char* password = "your wifi password"; // Replace with your WiFi Password

const int buzzerPin = 27;
const int pushbuttonPin = 4;
bool buttonPress = false;

// Variables for dynamic serial input time
// int targetHour = -1;
// int targetMinute = -1;

// for AM and PM
String suffix = "AM";

//for toggle button state
bool toggle_button_press = false;

//toggle button gpio pin
const int toggle_push_button_pin = 12;

//next med index var.
int next_med_idx = 0;

//setting current compartment initially to 1
int current_compartment = 1;

// lid open flag
bool lidOpen = false;

//IR sensor GPIO pin
// const int irPin = 2;

int count_transition = 0;

//hastaken flag
bool hasTaken = false;

const int passive_BUZZER_PIN = 23; // Connect passive buzzer signal pin to GPIO 23

String displayText = "";

int blueLedPin = 32;

// Happy 3-note ascending frequencies (C6, E6, G6 triad)
int successNotes[] = { 1047, 1318, 1568 };

void playSuccessTune() {
  for (int i = 0; i < 3; i++) {
    tone(passive_BUZZER_PIN, successNotes[i]); // Play note frequency
    delay(120);                       // Duration of the beep
    noTone(passive_BUZZER_PIN);               // Stop tone briefly
    delay(50);                        // Short pause between beeps
  }
}

int min_angle = 39;

void rotate_servo_open()
{
  for(int angle = 144; angle >= min_angle; angle--) 
  {
    myservo.write(angle);
    delay(44);
  }
}

void rotate_servo_close()
{
  for(int angle = min_angle;angle<=144;angle++)
  {
    myservo.write(angle);
    delay(44);
  }
}



class Schedule
{
public:
  int hour, minute, second, qty;
  int target_compartment;
  String medicine_name, suffix;

  Schedule()
    {
        hour = 0;
        minute = 0;
        second = 0;
        target_compartment = 0;
        medicine_name = "";
        qty = 0;
        suffix = "";
        
    }

  Schedule(int h, int m, int s, int tc, String med_name, int q, String sfx)
  {
    hour = h;
    minute = m;
    second = s;
    target_compartment = tc;
    medicine_name = med_name;
    qty = q;
    suffix = sfx;
  }
};
   
// // -------------------------------------
// // Create a dynamic list that can grow as the user adds medicines via Serial
// // assign a value, so Now you can safely use indices to assign values
// std::vector<Schedule> sch;
// // --------------------------------------
// creating copy
std::vector<Schedule> sch;
//------------------------------------------

void setup() {
  Serial.begin(115200);

  // Initialize I2C pins for ESP32 (SDA = 21, SCL = 22)
  Wire.begin(21, 22);

  pinMode(buzzerPin, OUTPUT);
  pinMode(pushbuttonPin, INPUT_PULLUP);
  pinMode(toggle_push_button_pin, INPUT_PULLUP);
  pinMode(blueLedPin, OUTPUT);
  
  // pinMode(irPin, INPUT); 
  digitalWrite(buzzerPin, LOW);
  

  ESP32PWM::allocateTimer(0);
  myservo.setPeriodHertz(50);
  myservo.attach(13, 500, 2400);

  //set speed of Stepper Motor in RPM
  myStepper.setSpeed(5);

  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println(F("SSD1306 allocation failed"));
    while(1);
  }

  display.clearDisplay();
  display.setTextSize(1.99, 2.0);
  display.setTextColor(SSD1306_WHITE);

  // Connect to Wi-Fi
  WiFi.begin(ssid, password);
  // Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  // Serial.println("\nWiFi connected!");

  // Initialize and get time from NTP server (IST is +5.5 hours = 19800)
  configTime(19800, 0, "pool.ntp.org", "time.nist.gov");
  
  // Serial.println("Please enter target time in HH:MM format via Serial Monitor:");
}

// rotate carousel through stepper------
void rotate_stepper(int &current_comp, int &target_comp)
{
  int change = abs(target_comp - current_comp); // Fixed: math.abs to standard abs()
  myStepper.step(change * 512);
  current_comp = target_comp;
}
// ------------------------------------

void loop() {
  // Check if user entered time via Serial Monitor in HH:MM format
  if (Serial.available() > 0) 
  {
    String input = Serial.readStringUntil('\n');
    input.trim();

    if(input == "CLEAR")
    {
        sch.clear();
        Serial.println("Schedule Cleared");
        return;
    }
    
    // Existing medicine parsing logic
    if (input.length() > 0) 
    {
      // Find space indices from right to left and left to right
      int firstSpace = input.indexOf(' ');
      int lastSpace = input.lastIndexOf(' ');
      int secondLastSpace = input.lastIndexOf(' ', lastSpace - 1); 
      
      if (firstSpace != -1 && lastSpace != -1 && secondLastSpace != -1 && firstSpace != secondLastSpace) 
      {
        // Extract quantity, medicine name, time, and suffix
        int quantity = input.substring(0, firstSpace).toInt();
        String medName = input.substring(firstSpace + 1, secondLastSpace);
        String timeStr = input.substring(secondLastSpace + 1, lastSpace);
        String suffix_user = input.substring(lastSpace + 1);

        suffix_user.toUpperCase();
        
        if (timeStr.length() == 5 && timeStr.charAt(2) == ':') 
        {
          int userHour = timeStr.substring(0, 2).toInt();
          int userMinute = timeStr.substring(3, 5).toInt();
          
          int totalMinutes;
          if (userHour != 12 && suffix_user == "PM") 
          { 
            userHour += 12;
          }
          else if (suffix_user == "AM" && userHour == 12)
          {
            userHour = 0;
          }
          totalMinutes = userHour * 60 + userMinute;
          
          int targetIndex = -1;

          if (totalMinutes >= 360 && totalMinutes <= 720) {
            targetIndex = 0;
          } 
          else if (totalMinutes >= 721 && totalMinutes <= 1020) {
            targetIndex = 1;
          } 
          else if (totalMinutes >= 1021 && totalMinutes <= 1260) {
            targetIndex = 2;
          } 
          else {
            targetIndex = 3;
          }
          
          // --------------------------------------
          // Push to vector with updated constructor including quantity
          sch.push_back(
              Schedule(
                  userHour,
                  userMinute,
                  0,
                  targetIndex + 1,
                  medName,
                  quantity,
                  suffix_user
              )
          );

          // sch = sch_user;//assigning copy

          // Display feedback on serial monitor
          Serial.println(input);
          Serial.print("Quantity: ");
          Serial.print(quantity);
          Serial.print(" | Medicine \"");
          Serial.print(medName);
          Serial.print("\" added to compartment no ");
          Serial.print(targetIndex + 1);
          Serial.print(" at time \"");
          Serial.print(timeStr);
          Serial.print(" ");
          Serial.print(suffix_user);
          Serial.println("\"");
          
          // display.clearDisplay();
          // display.setCursor(0, 0);
          // display.print("Set: " + medName);
          // display.setCursor(0, 16);
          // display.print("Comp " + String(targetIndex + 1) + " " + timeStr);
          // display.display();

        }
        else 
        {
          // Serial.println("Invalid format! Please use HH:MM (e.g., 23:15)");
        }
      }
    }
  }

  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    // Serial.println("Failed to obtain time");
    delay(1000);
    return;
  }

  // --------------------logic to display time on oled display---------------------

  String month_name = "";
  // if(timeinfo.tm_mon == 10) {
  //     month_name = "Nov";
  // } else {
  //     // Basic fallback to print month number or short name if not November
  //     month_name = String(timeinfo.tm_mon + 1); 
  // }
  const char* month_abbrev[] = {"Jan", "Feb", "Mar", "April", "May", "June", "July", "Aug", "Sep", "Oct", "Nov", "Dec"};
  
  month_name = month_abbrev[timeinfo.tm_mon];
  
  const char* weekday_abbrev[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
  String weekday = weekday_abbrev[timeinfo.tm_wday];
  String topline = weekday + ", " + month_name + " " + timeinfo.tm_mday + " - " + String(timeinfo.tm_year + 1900);
  
  int h = timeinfo.tm_hour;
  int m = timeinfo.tm_min;

  String str_h, str_m;

  if(h == 0) {
    h += 12;
    suffix = "AM";
  }
  else if(h > 12 && h <= 23) {
    h -= 12;
    suffix = "PM";
  }
  else if(h == 12) {
    suffix = "PM";
  }
  else {
    suffix = "AM";
  }
  String bottomline = "";
  if ((h>=0 && h<=9)&&(m>=0 && m<=9)) bottomline = String("0"+String(h)) + ":" + String("0"+String(m)) + " " + suffix;
  else if(h>=0 && h<=9) bottomline = ("0"+String(h)) + ":" + (String(m)) + " " + suffix;
  else if(m>=0 && m<=9) bottomline = String(h) + ":" + String("0"+String(m)) + " " + suffix;
  else bottomline = String(h) + ":" + String(m) + " " + suffix;

  if(toggle_button_press == false)
  {
    display.clearDisplay();
    display.setTextSize(1.9, 2.0);
    display.setCursor(0, 0);
    display.print(topline);
    display.setCursor(0, 32);
    display.print(bottomline);
    display.display();
    // display.clearDisplay();

    // display.setTextSize(1);
    // display.setCursor(0,0);
    // display.print(topline);     // Mon, Nov 10 - 2026

    // display.setTextSize(3);
    // display.setCursor(0,28);
    // display.print(bottomline);  // 09:53 PM

    // display.display();
  }
  // ------------------------------------------------------------------------------------------
  
  //PUSH BUTTON LOGIC
  int toggle_val = digitalRead(toggle_push_button_pin);
  // Serial.print("TOGGLE VAL: "); Serial.println(toggle_val);
  if (toggle_val == 0)//enter when button is pressed
  {
      if(sch.size() == 0)
      {
        toggle_button_press = true;
        display.clearDisplay();

        display.setTextColor(SSD1306_WHITE);

        display.setTextSize(3);
        display.setCursor(18, 0);
        display.print("EMPTY");

        display.setTextSize(2);
        display.setCursor(16, 40);
        display.print("SCHEDULE");

        display.display();
      }

      else
      {
        // ---LOGIC FOR OLED SCREEN TOGGLE
        toggle_button_press = true;
        
        String tl_toggle = "Next Pill: "+String(sch[next_med_idx].qty) + " - " + sch[next_med_idx].medicine_name;

        int h = sch[next_med_idx].hour;
        int m = sch[next_med_idx].minute;

        if(h == 0) {
          h += 12;
        }
        else if(h > 12 && h <= 23) {
          h -= 12;
        }

        String bl_toggle_after = "";
        if ((h>=0 && h<=9)&&(m>=0 && m<=9)) bl_toggle_after = String("0"+String(h)) + ":" + String("0"+String(m));
        else if(h>=0 && h<=9) bl_toggle_after = ("0"+String(h)) + ":" + (String(m));
        else if(m>=0 && m<=9) bl_toggle_after = String(h) + ":" + String("0"+String(m));
        else bl_toggle_after = String(h) + ":" + String(m);
        String bl_toggle = "At "+bl_toggle_after+" "+sch[next_med_idx].suffix;

        display.clearDisplay();

        display.setCursor(0, 0);
        display.setTextSize(1.9, 2.0);
        display.print(tl_toggle);

        display.setCursor(0, 32);
        display.setTextSize(1.9, 2.0);
        display.print(bl_toggle);

        display.display();
        //to render the above lines on OLED
      }
  }
  else
  {
    toggle_button_press = false;
  }
  

  // Check if target time has been set and matches current time
  int j = 0;
  while(j < sch.size())
  {
      //enter below if when current time matches medicine time
      if (sch[j].medicine_name != "" && (timeinfo.tm_hour == sch[j].hour) && (timeinfo.tm_min == sch[j].minute) && (timeinfo.tm_sec>=0 && timeinfo.tm_sec<=3)) {
        
        rotate_stepper(current_compartment, sch[j].target_compartment);
        current_compartment = 1;
        digitalWrite(19, LOW);
        digitalWrite(5, LOW);
        digitalWrite(18, LOW);
        digitalWrite(25, LOW);

        displayText = String(sch[j].qty) + " - " + sch[j].medicine_name;
        display.clearDisplay();
        display.setTextSize(1.8, 2.0);

        display.setCursor(0, 0);
        display.print("Take:");

        display.setCursor(0, 16);
        display.print(displayText);

        display.setCursor(0, 34);
        display.print(bottomline);
        display.display();

        next_med_idx = (j+1)%(sch.size());
        Serial.print("sch.size(): "); Serial.println(sch.size());
        Serial.print("next_med_idx: "); Serial.println(next_med_idx);
        
        
        while (buttonPress == false) 
        {
            struct tm checkTime;
            if ((!getLocalTime(&checkTime) || checkTime.tm_hour != sch[j].hour || checkTime.tm_min != sch[j].minute)) {
              digitalWrite(buzzerPin, LOW);
              buttonPress = false;
              break;
            }

            while(buttonPress == false) 
            {
              int val = digitalRead(pushbuttonPin);
              if(val == 0) 
              {
                buttonPress = true;
                Serial.println("BUTTON PRESSED");

                display.clearDisplay();

                display.setTextColor(SSD1306_WHITE);
                display.setTextSize(2);

                display.setCursor(0, 24);
                display.print("OPENING LID...");

                display.display();

                rotate_servo_open();//144 to (min = 39)
                lidOpen = true;
                digitalWrite(blueLedPin, HIGH);

                break;
              }

              for (int i = 0; i < 3; i++) 
              {
                int valCheck = digitalRead(pushbuttonPin);
                if(valCheck == 0) 
                {
                  buttonPress = true;
                  
                  // display.clearDisplay();

                  // display.setTextColor(SSD1306_WHITE);
                  // display.setTextSize(2);

                  // // Center horizontally and vertically
                  // display.setCursor(0, 24);

                  // display.print("OPENING");
                  // display.setCursor(0, 48);
                  // display.print("LID...");

                  // display.display();

                  rotate_servo_open();
                  digitalWrite(blueLedPin, HIGH);
                  
                  lidOpen = true;
                  Serial.println("BUTTON PRESSED");
                  digitalWrite(buzzerPin, LOW);
                  break;
                }

                digitalWrite(buzzerPin, HIGH);
                delay(200);
                digitalWrite(buzzerPin, LOW);
                delay(200);
              }//end of buzzer logic: for loop
              
              if (buttonPress) break;
              delay(1000);
            }//end of inner while
        }//end of outer while
        
        display.clearDisplay();
      }//end of if(sch[j].medicine_name != "" && (timeinfo.tm_hour == sch[j].hour) && (timeinfo.tm_min == sch[j].minute))

      j++;
  }//end of while(j <sch.size())

  buttonPress = false;

  // while(lidOpen == true && hasTaken == false)
  // {
  //   display.clearDisplay();
  //   display.setTextSize(2.0);

  //   display.setCursor(0, 0);
  //   display.print("Take:");

  //   display.setCursor(0, 24);
  //   display.print(displayText);

  //   display.display();

  //   int irReading = digitalRead(irPin);
  //   if(irReading == 0 && count_transition == 0)
  //   {
  //     count_transition++;
  //   }
  //   else if(irReading == 1 && count_transition == 1)
  //   {
  //     count_transition++;
  //   }
  //   // else if(irReading == 0 && count_transition == 2)
  //   // {
  //   //   count_transition++;
  //   // }

  //   if(count_transition == 2)
  //   {
  //       count_transition = 0;
  //       hasTaken = true;
        
  //       display.clearDisplay();

  //       display.setTextColor(SSD1306_WHITE);
  //       display.setTextSize(2);

  //       // Center horizontally and vertically
  //       display.setCursor(0, 24);
  //       display.print("PILL");
        
  //       display.setCursor(0, 48);
  //       display.print("TAKEN");

  //       display.display();
  //       delay(1000);//play success tone after 1 sec of hand removal
  //       // call this function when the pill is successfully taken!
  //       playSuccessTune();

  //       break;

  //   }
  // }//end of while(lidOpen == true)

    
    while(lidOpen == true)
    // while(lidOpen == true && hasTaken == true)
    {
      // display.clearDisplay();

      // display.setTextColor(SSD1306_WHITE);
      // display.setTextSize(2);

      // display.setCursor(0, 0);
      // display.print("PRESS");

      // display.setCursor(0, 22);
      // display.print("BUTTON TO");

      // display.setCursor(0, 44);
      // display.print("CLOSE LID");

      // display.display();

      
      int val = digitalRead(pushbuttonPin);
      if(val == 0)
      {
        delay(900);
        // digitalWrite(buzzerPin, HIGH);
        // delay(200);
        // digitalWrite(buzzerPin, LOW);
        playSuccessTune();
        display.clearDisplay();


        display.setTextColor(SSD1306_WHITE);
        display.setTextSize(2);

        // Center horizontally and vertically
        display.setCursor(0, 24);
        display.print("CLOSING");

        display.setCursor(0, 48);
        display.print("LID...");

        display.display();
        rotate_servo_close();//(min = 39) to 144

        lidOpen = false;
        hasTaken = false;
        digitalWrite(blueLedPin, LOW);
        break;
      }
    }//end of 2nd while
  

  delay(1000);
}//end of void loop()
