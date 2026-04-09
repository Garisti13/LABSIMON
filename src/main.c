#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_rom_sys.h" //para delays en us
#include "esp_random.h" //numeros aleatorios para secuencia

//Filas
#define ROW1  25
#define ROW2  26
#define ROW3  27
#define ROW4  32
#define ROW5  33
#define ROW6  14

// COlumnas verdes

#define COL1  16
#define COL2  17
#define COL3  18
#define COL4  19
#define COL5  21
#define COL6  22


// Columnas rojas
#define COL_RED3  23
#define COL_RED4   4

//Pulsadores
#define BTN_Q0   5
#define BTN_Q1  13
#define BTN_Q2   2
#define BTN_Q3  15


// Tiempos

#define BLANK_US   1000 //Evita ghosting
#define ON_US      1500 //Tiempo que se enciende cada fila
#define SETTLE_US   200 // Tiempo de estabilización despues de activar col


// Matrices

static const int ROW_PINS[6] = {ROW1, ROW2, ROW3, ROW4, ROW5, ROW6};
static const int COL_PINS[6] = {COL1, COL2, COL3, COL4, COL5, COL6};
static const int COL_RED[2]  = {COL_RED3, COL_RED4};
static const int BTN_PINS[4] = {BTN_Q0, BTN_Q1, BTN_Q2, BTN_Q3};

static const int CENTER_ROWS[2] = {2, 3};  // ROW3, ROW4
static const int CENTER_COLS[2] = {2, 3};  // COL3, COL4

static const int Q_ROWS[4][3] = {
    {0,1,2}, {0,1,2},
    {3,4,5}, {3,4,5}
};
static const int Q_COLS[4][3] = {
    {0,1,2}, {3,4,5},
    {0,1,2}, {3,4,5}
};

// Carita feliz
static const int SMILE_LEDS[8][2] = {
    {1, 3},  // ROW2, COL4
    {2, 2},  // ROW3, COL3
    {2, 4},  // ROW3, COL5
    {2, 5},  // ROW3, COL6
    {3, 2},  // ROW4, COL3
    {3, 4},  // ROW4, COL5
    {3, 5},  // ROW4, COL6
    {4, 3},  // ROW5, COL4
};

//Niveles del juego
static int sequence[6];
static int current_level = 0;  // 0=nivel1 y 5=nivel6


//Salidas
static void init_gpio(void) {
    uint64_t mask = 0;
    for (int i = 0; i < 6; i++) {
        mask |= (1ULL << ROW_PINS[i]);
        mask |= (1ULL << COL_PINS[i]);
    }
    mask |= (1ULL << COL_RED3);
    mask |= (1ULL << COL_RED4);

    gpio_config_t out_conf = {
        .pin_bit_mask = mask,
        .mode         = GPIO_MODE_OUTPUT,
        .pull_up_en   = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&out_conf);

    //Entradas

    gpio_config_t btn_conf = {
        .pin_bit_mask = (1ULL << BTN_Q0) | (1ULL << BTN_Q1) |
                        (1ULL << BTN_Q2) | (1ULL << BTN_Q3),
        .mode         = GPIO_MODE_INPUT,
        .pull_up_en   = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type    = GPIO_INTR_DISABLE,
    };
    gpio_config(&btn_conf);
}

//Apagar todo
static void all_off(void) {
    for (int i = 0; i < 6; i++) gpio_set_level(ROW_PINS[i], 1);
    esp_rom_delay_us(BLANK_US);
    for (int i = 0; i < 6; i++) gpio_set_level(COL_PINS[i], 0);
    gpio_set_level(COL_RED3, 0);
    gpio_set_level(COL_RED4, 0);
    esp_rom_delay_us(SETTLE_US);
}

// Encender cuadrantes

static void light_quad(int q, int ms) {
    uint32_t end = xTaskGetTickCount() + pdMS_TO_TICKS(ms);
    while (xTaskGetTickCount() < end) {
        for (int r = 0; r < 3; r++) {
            for (int i = 0; i < 6; i++) gpio_set_level(ROW_PINS[i], 1);
            esp_rom_delay_us(BLANK_US);
            for (int i = 0; i < 6; i++) gpio_set_level(COL_PINS[i], 0);
            for (int c = 0; c < 3; c++) {
                gpio_set_level(COL_PINS[Q_COLS[q][c]], 1);
            }
            esp_rom_delay_us(SETTLE_US);
            gpio_set_level(ROW_PINS[Q_ROWS[q][r]], 0);
            esp_rom_delay_us(ON_US);
        }
    }
    all_off();
}


// Enciende 4 leds centrales de paso de nivel

static void light_green_center(int ms) {
    uint32_t end = xTaskGetTickCount() + pdMS_TO_TICKS(ms);
    while (xTaskGetTickCount() < end) {
        for (int r = 0; r < 2; r++) {
            for (int i = 0; i < 6; i++) gpio_set_level(ROW_PINS[i], 1);
            esp_rom_delay_us(BLANK_US);
            for (int i = 0; i < 6; i++) gpio_set_level(COL_PINS[i], 0);
            gpio_set_level(COL_PINS[CENTER_COLS[0]], 1);
            gpio_set_level(COL_PINS[CENTER_COLS[1]], 1);
            esp_rom_delay_us(SETTLE_US);
            gpio_set_level(ROW_PINS[CENTER_ROWS[r]], 0);
            esp_rom_delay_us(ON_US);
        }
    }
    all_off();
}


// Enciende 4 leds rojos de error

static void light_red(int ms) {
    uint32_t end = xTaskGetTickCount() + pdMS_TO_TICKS(ms);
    while (xTaskGetTickCount() < end) {
        for (int r = 0; r < 2; r++) {
            for (int i = 0; i < 6; i++) gpio_set_level(ROW_PINS[i], 1);
            esp_rom_delay_us(BLANK_US);
            for (int i = 0; i < 6; i++) gpio_set_level(COL_PINS[i], 0);
            gpio_set_level(COL_RED[0], 1);
            gpio_set_level(COL_RED[1], 1);
            esp_rom_delay_us(SETTLE_US);
            gpio_set_level(ROW_PINS[CENTER_ROWS[r]], 0);
            esp_rom_delay_us(ON_US);
        }
    }
    all_off();
}

//Multiplexado de leds de cara feliz
static void light_smile(int ms) {
    uint32_t end = xTaskGetTickCount() + pdMS_TO_TICKS(ms);
    while (xTaskGetTickCount() < end) {
        for (int led = 0; led < 8; led++) {
            int row = SMILE_LEDS[led][0];
            int col = SMILE_LEDS[led][1];

            for (int i = 0; i < 6; i++) gpio_set_level(ROW_PINS[i], 1);
            esp_rom_delay_us(BLANK_US);
            for (int i = 0; i < 6; i++) gpio_set_level(COL_PINS[i], 0);
            gpio_set_level(COL_PINS[col], 1);
            esp_rom_delay_us(SETTLE_US);
            gpio_set_level(ROW_PINS[row], 0);
            esp_rom_delay_us(ON_US);
        }
    }
    all_off();
}

//3 parpadeos por nivel completado
static void anim_level_complete(void) {
    for (int i = 0; i < 3; i++) {
        light_green_center(300);
        all_off();
        vTaskDelay(pdMS_TO_TICKS(150));
    }
}

// ============================================================
// ANIMACION ERROR — 3 parpadeos rojos
// ============================================================
static void anim_error(void) {
    for (int i = 0; i < 3; i++) {
        light_red(200);
        all_off();
        vTaskDelay(pdMS_TO_TICKS(150));
    }
}


// ANIMACION VICTORIA 
//Carita feliz 

static void anim_win(void) {
    // Carita feliz 3 segundos
    light_smile(3000);
    all_off();
    vTaskDelay(pdMS_TO_TICKS(500));

    // Recorrer cuadrantes 3 veces
    for (int rep = 0; rep < 3; rep++) {
        for (int q = 0; q < 4; q++) {
            light_quad(q, 200);
            all_off();
            vTaskDelay(pdMS_TO_TICKS(50));
        }
    }

    // Flash general 4 veces
    for (int b = 0; b < 4; b++) {
        uint32_t end = xTaskGetTickCount() + pdMS_TO_TICKS(200);
        while (xTaskGetTickCount() < end) {
            for (int r = 0; r < 6; r++) {
                for (int i = 0; i < 6; i++) gpio_set_level(ROW_PINS[i], 1);
                esp_rom_delay_us(BLANK_US);
                for (int i = 0; i < 6; i++) gpio_set_level(COL_PINS[i], 1);
                esp_rom_delay_us(SETTLE_US);
                gpio_set_level(ROW_PINS[r], 0);
                esp_rom_delay_us(ON_US);
            }
        }
        all_off();
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}


// Mostrar secuencia

static void show_sequence(void) {
    all_off();
    vTaskDelay(pdMS_TO_TICKS(600));
    for (int i = 0; i <= current_level; i++) {
        light_quad(sequence[i], 700);
        all_off();
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    vTaskDelay(pdMS_TO_TICKS(400));
}

//Entrada de boton de usuario, sino ingresa nada return -1
static int wait_button(void) {
    uint32_t timeout = xTaskGetTickCount() + pdMS_TO_TICKS(8000);
    while (xTaskGetTickCount() < timeout) {
        for (int i = 0; i < 4; i++) {
            if (gpio_get_level(BTN_PINS[i]) == 0) {
                vTaskDelay(pdMS_TO_TICKS(50));
                while (gpio_get_level(BTN_PINS[i]) == 0);
                vTaskDelay(pdMS_TO_TICKS(50));
                return i;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    return -1;
}

//Inicio de juego
static void start_game(void) {
    current_level = 0;
    all_off();
    for (int i = 0; i < 6; i++) {
        sequence[i] = esp_random() % 4;
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
}


// APP MAIN

void app_main(void) {
    init_gpio();
    all_off();
    vTaskDelay(pdMS_TO_TICKS(1000));
    start_game();

    while (1) {
        // 1. Mostrar secuencia del nivel actual
        show_sequence();

        // 2. Leer input sin feedback intermedio
        bool failed = false;
        for (int i = 0; i <= current_level; i++) {
            int pressed = wait_button();
            if (pressed != sequence[i]) {
                anim_error();
                vTaskDelay(pdMS_TO_TICKS(500));
                start_game();
                failed = true;
                break;
            }
        }

        if (failed) continue;

        // 3. Nivel completado
        anim_level_complete();
        vTaskDelay(pdMS_TO_TICKS(500));

        current_level++;

        if (current_level > 5) {
            // Ganó los 6 niveles
            anim_win();
            vTaskDelay(pdMS_TO_TICKS(1000));
            start_game();
        } else {
            vTaskDelay(pdMS_TO_TICKS(800));
        }
    }
}