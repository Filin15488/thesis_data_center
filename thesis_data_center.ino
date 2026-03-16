#include <OneWire.h>
#include <DallasTemperature.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ------------------------ Пины ------------------------
#define FAN_PWM 9         // PWM пин вентилятора
#define TACH_PIN 2        // Tach пин вентилятора
#define ONE_WIRE_BUS 3    // DS18B20 подключаем к пину 3
LiquidCrystal_I2C lcd(0x27, 16, 2);

// ------------------------ DS18B20 ------------------------
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);

// ------------------------ Переменные ------------------------
volatile unsigned int tachCounter = 0;
unsigned long lastCheck = 0;
float rpmSmooth = 0;

// ------------------------ Настройка ------------------------
void setup() {
    Serial.begin(9600);

    lcd.begin(16, 2);
    lcd.backlight();
    lcd.clear();

    pinMode(FAN_PWM, OUTPUT);
    pinMode(TACH_PIN, INPUT_PULLUP);

    // Настройка прерывания на Tach
    attachInterrupt(digitalPinToInterrupt(TACH_PIN), countTach, FALLING);

    // Настройка Timer1 на Fast PWM ~25kHz
    TCCR1A = _BV(COM1A1) | _BV(WGM11);
    TCCR1B = _BV(WGM13) | _BV(WGM12) | _BV(CS10);
    ICR1 = 640;  // TOP → 25 kHz

    // Инициализация DS18B20
    sensors.begin();

    lastCheck = millis();
}

// ------------------------ Прерывание для Tach ------------------------
void countTach() {
    tachCounter++;
}

// ------------------------ Основной цикл ------------------------
void loop() {
    // Проверка интервала 1 секунда
    if (millis() - lastCheck >= 1000) {
        lastCheck = millis();

        // --- Считываем температуру ---
        sensors.requestTemperatures();
        float tempC = sensors.getTempCByIndex(0);  // первый датчик на шине

        // --- Переводим температуру в PWM ---
        // Минимум 20% (≈128), максимум 100% (≈640)
        float x = constrain(tempC, 15.0, 60.0);      // ограничиваем диапазон
        float tNorm = (x - 15.0) / (60.0 - 15.0); // нормализуем 0…1
        float curve = tNorm * tNorm;              // нелинейная кривая
        int duty = 32 + curve * (640 - 32);     // 20%…100%
        OCR1A = duty;

        // --- Считаем RPM ---
        unsigned int rpmCurrent = (tachCounter * 60) / 2;  // 2 импульса за оборот
        tachCounter = 0;

        // --- Скользящее сглаживание RPM ---
        rpmSmooth = 0.7 * rpmSmooth + 0.3 * rpmCurrent;

        // --- Вывод в Serial ---
        Serial.print("Temp: ");
        Serial.print(tempC, 1);
        Serial.print(" C | PWM: ");
        Serial.print(duty);
        Serial.print(" | RPM: ");
        Serial.println(rpmSmooth, 0);

        // --- ВЫВОД НА LCD ДИСПЛЕЙ ---
        lcd.clear();
        
        // Первая строка - температура
        lcd.setCursor(0, 0);
        lcd.print("Temp: ");
        lcd.print(tempC, 1);
        lcd.print(" C");
        
        // Вторая строка - обороты вентилятора
        lcd.setCursor(0, 1);
        lcd.print("RPM: ");
        
        // Форматируем вывод RPM
        if (rpmSmooth < 10000) {
            lcd.print(" "); // Добавляем пробел для выравнивания
        }
        lcd.print(rpmSmooth, 0);
        lcd.print(" rpm");
    }
}