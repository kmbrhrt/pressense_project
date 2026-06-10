#include <Wire.h>
#include <SPI.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include "QuickStats.h"

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define SCREEN_ADDRESS 0x3D
#define OLED_RESET    -1  

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define BMP_SCK 13   //SCL
#define BMP_MISO 10   //SDO
#define BMP_MOSI 12   //SDA
#define BMP_CS 11     //CSB

Adafruit_BMP280 bmp(BMP_CS, BMP_MOSI, BMP_MISO, BMP_SCK);

const int numreadings = 18;  //  データを18個集める
float readings[numreadings];
unsigned long previousMillis = 0;
const unsigned long interval = 1200000; // 20分に一回

const int redPin = 7; // 赤、大
const int yellowPin = 6; // 黄、中
const int bluePin = 5; // 青、小

bool filled = false; // 初期状態ではまだ180個たまっていない
bool initialized = false; // ← 初期化済みかどうかを記録するフラグ

void setup() {
  Serial.begin(9600);

  pinMode(7, OUTPUT);
  pinMode(6, OUTPUT);
  pinMode(5, OUTPUT);

  if (!bmp.begin()) {
    Serial.println("BMP280センサーの初期化失敗");
    while (1);
  }

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLEDディスプレイの初期化失敗");
    while (1);
  }

  // 初期化：readingsを0で埋めておく
  for (int i = 0; i < numreadings; i++) {
    readings[i] = 0.0;
  }
  
  display.clearDisplay();
  display.display();
}

void loop() {
  
  QuickStats stats;
  unsigned long currentMillis = millis();
  float temperature = bmp.readTemperature();
  float hpa = bmp.readPressure() / 100;

  if (!initialized) {
    float firstValue = bmp.readPressure() / 100;
    for (int i = 0; i < numreadings; i++) {
      readings[i] = firstValue;  //  最初に読みっとった気圧データを18個ぶん埋める
      }
    initialized = true; // 初期化完了
    previousMillis = millis(); // 測定タイミングのリセット
    return; // 次のループへ
  }

  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;

    // センサーから気圧取得
    float n = bmp.readPressure() / 100; // hPa

    // readings[]を1つずらして、新しい値を末尾に追加
    for (int i = 0; i < numreadings - 1; i++) {
      readings[i] = readings[i + 1];
    }
    readings[numreadings - 1] = n;

    /* なぜか動かなくなる原因
      // 結果の表示
      if (filled || readings[0] != 0.0) { // ある程度たまったら表示開始
        QuickStats stats;
        Serial.println("=== 最新180個のデータ ===");
        Serial.print("最小気圧："); Serial.println(stats.minimum(readings, numreadings));
        Serial.print("最大気圧："); Serial.println(stats.maximum(readings, numreadings));
        Serial.println();
      }
    */
    
    // 一度180個埋まったら以降は毎回表示
    filled = true;
  }
  
  int maxIndex = findMaxIndex(readings, numreadings);
  int minIndex = findMinIndex(readings, numreadings);
  
  float maxVal = readings[maxIndex];
  float minVal = readings[minIndex];
  float Pressdiff = stats.maximum(readings, numreadings) - stats.minimum(readings, numreadings);
  float Indexdiff = maxVal - minVal;

  if (maxIndex < minIndex) {  //  MaxがMinより早く取得された ＝ 気圧が低下している
    Pressdiff = -Pressdiff;
  }

  if (Pressdiff <= -5.0 || Pressdiff >= 5.0) {  // 気圧差が5以上の時、赤青黄点灯
    digitalWrite(bluePin, HIGH);
    digitalWrite(yellowPin, HIGH);
    digitalWrite(redPin, HIGH);
  } else if (Pressdiff <= -3.0 || Pressdiff >= 3.0) {  // 気圧差が3以上の時、青黄点灯
    digitalWrite(bluePin, HIGH);
    digitalWrite(yellowPin, HIGH);
    digitalWrite(redPin, LOW);
  } else if (Pressdiff <= -1.0 || Pressdiff >= 1.0) {  // 気圧差が1以上の時、青点灯
    digitalWrite(bluePin, HIGH);
    digitalWrite(yellowPin, LOW);
    digitalWrite(redPin, LOW);
  } else {  // どれにも該当しないときはすべて消灯
    digitalWrite(bluePin, LOW);
    digitalWrite(yellowPin, LOW);
    digitalWrite(redPin, LOW);
  }

  display.clearDisplay();
  display.setTextColor(WHITE);

  // 温度表示
  display.setCursor(0, 0);
  display.setTextSize(2);
  display.print(temperature, 1);  // 小数点1桁
  display.setCursor(50, 7);
  display.setTextSize(1);
  display.print("'C");

  // 気圧表示
  display.setCursor(0, 18);
  display.setTextSize(2);
  display.print(hpa, 1);
  display.setCursor(75, 27);
  display.setTextSize(1);
  display.print("hPa");

  // 最大気圧表示
  display.setCursor(68, 43);
  display.print("Max");
  display.print(stats.maximum(readings, numreadings), 1);

  // 最小気圧表示
  display.setCursor(68, 55);
  display.print("Min");
  display.print(stats.minimum(readings, numreadings), 1);

  // 気圧差表示
  display.setCursor(3, 38);
  display.print("dP 6h");
  display.setCursor(3, 48);
  display.setTextSize(2);
  display.print(Pressdiff, 1);

  display.drawRect(0, 36, 57, 28, WHITE);
  
  display.display();
  delay(1000);
}

int findMaxIndex(float array[], int size) {
  int maxIndex = 0; // 最初は0番目が最大だと思う
  for (int i = 1; i < size; i++) {
    if (array[i] > array[maxIndex]) {
      maxIndex = i; // より大きい値があったら、そっちが最大
    }
  }
  return maxIndex; // 最後に残ったインデックスが最大値の場所
}

int findMinIndex(float array[], int size) {
  int minIndex = 0;
  for (int i = 1; i < size; i++) {
    if (array[i] < array[minIndex]) {
      minIndex = i;
    }
  }
  return minIndex;  //  最小値の場所も同じように求める
}