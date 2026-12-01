#include "PIDKiln.h"
#include "ui/PIDKiln_lcd_internal.h"
/*
** Pidkiln input (rotary encoder, buttons) subsystem
**
*/

// Other variables
//

// Vars for interrupt function to keep track on encoder
volatile int lastEncoded = 0;
volatile int encoderValue = 0;
volatile unsigned long encoderButton = 0;

/* Cached at Setup_Input — prefs apply on reboot only */
static uint8_t enc_pin_a = DEFAULT_PIN_ENC_A;
static uint8_t enc_pin_b = DEFAULT_PIN_ENC_B;
static uint8_t enc_pin_btn = DEFAULT_PIN_ENC_BTN;

// Global value of the encoder position
int lastencoderValueT = 0;
byte menu_pos=0,screen_pos=0;

// Tell compiler it's interrupt function - otherwise it won't work on ESP
void ICACHE_RAM_ATTR handleInterrupt ();


// What to do if button pressed in menu
//
void pressed_menu(){
  switch(LCD_Menu){
    case M_SCR_MAIN_VIEW: LCD_display_main_view(); break;
    case M_LIST_PROGRAMS: LCD_display_programs(); break;
    case M_QUICK_PROGRAM: LCD_Display_quick_program(0,0); break;
    case M_INFORMATIONS: LCD_Display_info(); break;
    case M_PREFERENCES: LCD_Display_prefs(); break;
    case M_CONNECT_WIFI: LCD_Reconect_WiFi(); break;
    case M_ABOUT: LCD_Display_about(); break;
    case M_RESTART: Restart_ESP("user"); break;
    default: break;
  }
}



// Just redirect pressed button to separate functions
//
void button_Short_Press(){
  DBG dbgLog(LOG_DEBUG,"[INPUT] Short press. Current view %d\n",(int)LCD_State);
  if(LCD_State==SCR_MENU) pressed_menu();
  else if(LCD_State==SCR_MAIN_VIEW && LCD_Main==MAIN_VIEW3) LCD_display_mainv3(0,2);
  else if(LCD_State==SCR_PROGRAM_LIST) LCD_Display_program_summary(0,0);
  else if(LCD_State==SCR_PROGRAM_SHOW) LCD_Display_program_summary(0,2);
  else if(LCD_State==SCR_PROGRAM_DELETE) LCD_Display_program_delete(0,1);
  else if(LCD_State==SCR_PROGRAM_FULL) LCD_Display_program_summary(0,1);
  else if(LCD_State==SCR_QUICK_PROGRAM) LCD_Display_quick_program(0,2);
  else LCD_display_menu();  // if pressed something else - go back to menu
}


// Handle long press on encoder
//
void button_Long_Press(){
  
  if(LCD_State==SCR_MENU){ // we are in menu - switch to main screen
    LCD_State=SCR_MAIN_VIEW;
    LCD_display_main_view();
    return;
  }else if(LCD_State==SCR_PROGRAM_SHOW){ // if we are showing program - go to program list
    LCD_State=SCR_PROGRAM_LIST;
    LCD_display_programs(); // LCD_Program is global
    return;
  }else{ // If we are in MAIN screen or Program list or in unknown area to to -> menu
    LCD_State=SCR_MENU; // switching to menu
    LCD_display_menu();
    return;    
  }
}


// Handle or rotation encoder input
//
void Rotate(){

// If we are in MAIN screen view
  if(LCD_State==SCR_MAIN_VIEW){
    if(LCD_Main==MAIN_VIEW3 && Program_run_size){ // if we are on third screen and program is loaded - let the screen 3 know about turn
      LCD_display_mainv3(encoderValue,1);
      return;
    }
    if(encoderValue<0){   // other screens just go...
      if(LCD_Main>MAIN_VIEW1) LCD_Main=(LCD_MAIN_View_enum)((int)LCD_Main-1);
      LCD_display_main_view();
      return;
    }else{
      if(LCD_Main<MAIN_end-1) LCD_Main=(LCD_MAIN_View_enum)((int)LCD_Main+1);
      LCD_display_main_view();
      return;
    }
  }else if(LCD_State==SCR_MENU){
    DBG dbgLog(LOG_DEBUG,"[INPUT] Rotate, SCR_MENU: Encoder turn: %d, Sizeof menu %d, Menu nr %d, \n",encoderValue, M_END, LCD_Menu);
    if(encoderValue<0){
      if(LCD_Menu>M_SCR_MAIN_VIEW) LCD_Menu=(LCD_SCR_MENU_Item_enum)((int)LCD_Menu-1);
    }else{
      if(LCD_Menu<M_END-1) LCD_Menu=(LCD_SCR_MENU_Item_enum)((int)LCD_Menu+1);
    }
    LCD_display_menu();
    return;
  }else if(LCD_State==SCR_PROGRAM_LIST){
    DBG dbgLog(LOG_DEBUG,"[INPUT] Rotate, PROGRAMS: Encoder turn: %d\n",encoderValue);
    rotate_selected_program(encoderValue);
    LCD_display_programs();
  }else if(LCD_State==SCR_PROGRAM_SHOW) LCD_Display_program_summary(encoderValue,1);
  else if(LCD_State==SCR_PROGRAM_DELETE) LCD_Display_program_delete(encoderValue,0);
  else if(LCD_State==SCR_PROGRAM_FULL) LCD_Display_program_full(encoderValue);
  else if(LCD_State==SCR_PREFERENCES) LCD_Display_prefs(encoderValue);
  else if(LCD_State==SCR_QUICK_PROGRAM) LCD_Display_quick_program(encoderValue,1);
}







// Main input loop task function
//
void Input_Loop(void * parameter) {

  for(;;){
    if(encoderButton){
      vTaskDelay(pdMS_TO_TICKS(ENCODER_BUTTON_DELAY));
      if(digitalRead(enc_pin_btn)!=LOW){ // Button is still pressed - skip, perhaps it's a long press
        if(encoderButton+Long_Press>=millis()){ // quick press
          DBG dbgLog(LOG_DEBUG,"[INPUT] Button pressed %f seconds\n",(float)(millis()-encoderButton)/1000);
          button_Short_Press();
        }else{  // long press
          DBG dbgLog(LOG_DEBUG,"[INPUT] Button long pressed %f seconds\n",(float)(millis()-encoderButton)/1000);
          button_Long_Press();
        }
        encoderButton=0;
      }
    }else if(encoderValue!=0){
      vTaskDelay(pdMS_TO_TICKS(ENCODER_ROTATE_DELAY));
      Rotate(); // encoderValue is global..
      DBG dbgLog(LOG_DEBUG,"[INPUT] Encoder rotated %d\n",encoderValue);
      encoderValue=0;
    }else{
      // Service LCD redraw requests from Program_Loop (UI stays off control path)
      uint8_t lcd_req = Kiln_TakeLcdRefresh();
      if(lcd_req==LCD_REFRESH_MAIN_V1 && LCD_State==SCR_MAIN_VIEW && Program_run_size && LCD_Main==MAIN_VIEW1){
        LCD_display_mainv1();
      }else if(lcd_req==LCD_REFRESH_MAIN_V2 && LCD_State==SCR_MAIN_VIEW && LCD_Main==MAIN_VIEW2
               && (Program_run_state==PR_RUNNING || Program_run_state==PR_PAUSED)){
        LCD_display_mainv2();
      }
      // Idle: sleep so we do not busy-spin beside PID on core 0
      vTaskDelay(pdMS_TO_TICKS(20));
    }
  }
}


// Interrupt parser for rotary encoder and it's button
//
void handleInterrupt() {

  if(digitalRead(enc_pin_btn)==LOW){
      encoderButton=millis();
  }else{ // Those two events can be simultaneous - but this is also ok, usually user does not press and turn
    int MSB = digitalRead(enc_pin_a); //MSB = most significant bit
    int LSB = digitalRead(enc_pin_b); //LSB = least significant bit
    int encoded = (MSB << 1) |LSB; //converting the 2 pin value to single number
    int sum  = (lastEncoded << 2) | encoded; //adding it to the previous encoded value

    if(sum == 0b1101 || sum == 0b0100 || sum == 0b0010 || sum == 0b1011) encoderValue=1;
    if(sum == 0b1110 || sum == 0b0111 || sum == 0b0001 || sum == 0b1000) encoderValue=-1;

    lastEncoded = encoded; //store this value for next time
  }
}


// Setup all input pins and interrupts
//
void Setup_Input() {
  enc_pin_a = Prefs[PRF_PIN_ENC_A].value.uint8;
  enc_pin_b = Prefs[PRF_PIN_ENC_B].value.uint8;
  enc_pin_btn = Prefs[PRF_PIN_ENC_BTN].value.uint8;

  pinMode(enc_pin_a, INPUT_PULLUP);
  pinMode(enc_pin_b, INPUT_PULLUP);
  pinMode(enc_pin_btn, INPUT_PULLUP);

  attachInterrupt(enc_pin_a, handleInterrupt, CHANGE);
  attachInterrupt(enc_pin_b, handleInterrupt, CHANGE);
  attachInterrupt(enc_pin_btn, handleInterrupt, FALLING);

  xTaskCreatePinnedToCore(
              Input_Loop,       /* Task function. */
              "Input_loop",     /* String with name of task. */
              8192,             /* Stack size in bytes. */
              NULL,             /* Parameter passed as input of the task */
              1,                /* Priority of the task. */
              NULL,0);            /* Task handle. */
}
