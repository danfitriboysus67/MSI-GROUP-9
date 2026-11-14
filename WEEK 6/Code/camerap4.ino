/*
  Optimized ESP32-CAM Stream with DUAL MANUAL Servo Control (Phase 4)
  Horizontal Servo (GPIO 2) triggered by Button 1 (GPIO 13)
  Vertical Servo (GPIO 14) triggered by Button 2 (GPIO 15)
*/

#include "esp_camera.h"
#include <WiFi.h>
#include "esp_http_server.h"

// WiFi network credentials
const char* ssid = "Daboysus";
const char* password = "11112005";

#define PART_BOUNDARY "123456789000000000000987654321"
static const char* STREAM_CONTENT_TYPE = "multipart/x-mixed-replace; boundary=" PART_BOUNDARY;
static const char* STREAM_BOUNDARY = "\r\n--" PART_BOUNDARY "\r\n";
static const char* STREAM_PART = "Content-Type: image/jpeg\r\nContent-Length: %u\r\n\r\n";

httpd_handle_t stream_httpd = NULL;
httpd_handle_t camera_httpd = NULL;
int stream_port_number; 

// --- HARDWARE PINS ---
const int servoX_pin = 2;   // Horizontal Servo[cite: 5]
const int buttonX_pin = 13; // Horizontal trigger button
const int servoY_pin = 14;  // Phase 4: Vertical Servo[cite: 3]
const int buttonY_pin = 15; // Phase 4: Vertical trigger button

// --- SERVO X VARIABLES (Horizontal) ---
const int servoX_min = 1600; 
const int servoX_max = 8200; 
const int servoX_speed = 150; 
int servoX_pos = servoX_min; 
bool servoX_dir = true; 

// --- SERVO Y VARIABLES (Vertical) ---
const int servoY_min = 3000; // Adjusted range so the camera doesn't point straight down at the breadboard
const int servoY_max = 6000; 
const int servoY_speed = 100; 
int servoY_pos = servoY_min; 
bool servoY_dir = true; 

// stream_handler: handles video and dual-servo panning
static esp_err_t stream_handler(httpd_req_t *req) {
  camera_fb_t *fb = NULL;
  esp_err_t res = ESP_OK;
  size_t _jpg_buf_len = 0;
  uint8_t *_jpg_buf = NULL;
  char part_buf[64];

  res = httpd_resp_set_type(req, STREAM_CONTENT_TYPE);
  if (res != ESP_OK) return res;
  httpd_resp_set_hdr(req, "Access-Control-Allow-Origin", "*");

  while (true) {
    fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Camera capture failed");
      res = ESP_FAIL;
    } else {
      if (fb->format != PIXFORMAT_JPEG) {
        bool jpeg_converted = frame2jpg(fb, 80, &_jpg_buf, &_jpg_buf_len);
        esp_camera_fb_return(fb);
        fb = NULL;
        if (!jpeg_converted) {
          Serial.println("JPEG compression failed");
          res = ESP_FAIL;
        }
      } else {
        _jpg_buf_len = fb->len;
        _jpg_buf = fb->buf;
      }
    }

    if (res == ESP_OK) {
      size_t hlen = snprintf((char *)part_buf, 64, STREAM_PART, _jpg_buf_len);
      res = httpd_resp_send_chunk(req, (const char *)part_buf, hlen);
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, (const char *)_jpg_buf, _jpg_buf_len);
    }
    if (res == ESP_OK) {
      res = httpd_resp_send_chunk(req, STREAM_BOUNDARY, strlen(STREAM_BOUNDARY));
    }

    if (fb) {
      esp_camera_fb_return(fb);
      fb = NULL;
      _jpg_buf = NULL;
    } else if (_jpg_buf) {
      if (fb == NULL && _jpg_buf != NULL) free(_jpg_buf);
      _jpg_buf = NULL;
    }

    if (res != ESP_OK) break;

    // HORIZONTAL PANNING LOGIC[cite: 3]
    if (digitalRead(buttonX_pin) == LOW) { 
      ledcWrite(servoX_pin, servoX_pos);
      if (servoX_dir) {
        servoX_pos += servoX_speed;
        if (servoX_pos > servoX_max) servoX_dir = false;
      } else {
        servoX_pos -= servoX_speed;
        if (servoX_pos < servoX_min) servoX_dir = true;
      }
    }

    // VERTICAL PANNING LOGIC[cite: 3]
    if (digitalRead(buttonY_pin) == LOW) { 
      ledcWrite(servoY_pin, servoY_pos);
      if (servoY_dir) {
        servoY_pos += servoY_speed;
        if (servoY_pos > servoY_max) servoY_dir = false;
      } else {
        servoY_pos -= servoY_speed;
        if (servoY_pos < servoY_min) servoY_dir = true;
      }
    }

    // CRITICAL: Yield to let the FreeRTOS WiFi task process network packets
    vTaskDelay(pdMS_TO_TICKS(30)); 
  }
  return res;
}

// web_handler: builds the web page
static esp_err_t web_handler(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html");
  httpd_resp_set_hdr(req, "Content-Encoding", "identity");
  
  char webPage[175] = "";
  strcat(webPage, "<!doctype html> <html> <head> <title id='title'>ESP32-CAM</title> </head> <body> <img id='stream' src='http://");
  
  char address[20] = "";
  sprintf(address, "%d.%d.%d.%d:%d", WiFi.localIP()[0], WiFi.localIP()[1], WiFi.localIP()[2], WiFi.localIP()[3], stream_port_number);
  strcat(webPage, address);
  strcat(webPage, "/stream'> </body> </html>");
  
  int pageLength = strlen(webPage);
  return httpd_resp_send(req, (const char *)webPage, pageLength);
}

void startCameraServer() {
  httpd_config_t config = HTTPD_DEFAULT_CONFIG();
  
  httpd_uri_t index_uri = {
    .uri = "/",
    .method = HTTP_GET,
    .handler = web_handler,
    .user_ctx = NULL
  };
  
  httpd_uri_t stream_uri = {
    .uri = "/stream",
    .method = HTTP_GET,
    .handler = stream_handler,
    .user_ctx = NULL
  };

  if (httpd_start(&camera_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(camera_httpd, &index_uri);
  }

  config.server_port += 1;
  config.ctrl_port += 1;
  
  if (httpd_start(&stream_httpd, &config) == ESP_OK) {
    httpd_register_uri_handler(stream_httpd, &stream_uri);
    stream_port_number = config.server_port;
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println();

  // Initialize both buttons with internal pull-up resistors
  pinMode(buttonX_pin, INPUT_PULLUP);
  pinMode(buttonY_pin, INPUT_PULLUP);

  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = 5;
  config.pin_d1 = 18;
  config.pin_d2 = 19;
  config.pin_d3 = 21;
  config.pin_d4 = 36;
  config.pin_d5 = 39;
  config.pin_d6 = 34;
  config.pin_d7 = 35;
  config.pin_xclk = 0;
  config.pin_pclk = 22;
  config.pin_vsync = 25;
  config.pin_href = 23;
  config.pin_sscb_sda = 26;
  config.pin_sscb_scl = 27;
  config.pin_pwdn = 32;
  config.pin_reset = -1;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  
  config.frame_size = FRAMESIZE_QVGA; 
  config.jpeg_quality = 12; 
  config.fb_count = 2;

  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x", err);
    return;
  }

  // Initialize both servos on separate channels (ESP32 Core v3.x)
  ledcAttach(servoX_pin, 50, 16);
  ledcAttach(servoY_pin, 50, 16);
  
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
  }
  
  startCameraServer();
  
  Serial.print("Camera ready. Access it at: http://");
  Serial.println(WiFi.localIP());
}

void loop() {
  delay(10000);
}