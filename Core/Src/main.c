/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "MFRC522_STM32.h"
#include "i2c_lcd.h"
#include <stdio.h>

/* Private variables ---------------------------------------------------------*/
SPI_HandleTypeDef hspi1;
TIM_HandleTypeDef htim2;
I2C_HandleTypeDef hi2c1;

uint8_t uid[16];
MFRC522_t rfID = {&hspi1, GPIOA, GPIO_PIN_4, GPIOA, GPIO_PIN_3};

// Biáº¿n quáº£n lÃ½ bÃ£i Ä‘á»—
uint8_t car_count = 0;
uint8_t parked_uids[4][4] = {0}; // LÆ°u mÃ£ UID (4 byte) cá»§a tá»‘i Ä‘a 4 xe trong bÃ£i

// Biáº¿n tráº¡ng thÃ¡i há»‡ thá»‘ng cáº­p nháº­t cho cáº£ 2 chiá»u
typedef enum {
    IDLE_STATE,         // Tráº¡ng thÃ¡i chá» (Äá»£i xe á»Ÿ cá»•ng vÃ o hoáº·c ra)

    // Luá»“ng Ä‘i VÃ€O
    ENTRY_WAIT_RFID,    // Äá»£i quáº¹t tháº» vÃ o
    ENTRY_PASS_IR1,     // Äá»£i xe Ä‘i qua khá»i cá»•ng IR1
    ENTRY_WAIT_IR2,     // Äá»£i xe Ä‘i qua má»‘c an toÃ n IR2

    // Luá»“ng Ä‘i RA
    EXIT_WAIT_RFID,     // Äá»£i quáº¹t tháº» ra
    EXIT_PASS_IR2,      // Äá»£i xe Ä‘i qua khá»i cá»•ng IR2 (trong háº§m Ä‘i ra)
    EXIT_WAIT_IR1       // Äá»£i xe Ä‘i qua má»‘c an toÃ n IR1 (ra háº³n ngoÃ i)
} SystemState;

SystemState currentState = IDLE_STATE;

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_SPI1_Init(void);
static void MX_TIM2_Init(void);
static void MX_I2C1_Init(void);

/* USER CODE BEGIN 0 */
void Set_Servo_Angle(TIM_HandleTypeDef *htim, uint32_t channel, uint8_t angle)
{
    if (angle > 180) angle = 180;
    uint32_t pulse_length = 50 + (angle * (250 - 50) / 180);
    __HAL_TIM_SET_COMPARE(htim, channel, pulse_length);
}

// HÃ m hiá»ƒn thá»‹ mÃ n hÃ¬nh chá» máº·c Ä‘á»‹nh
void Update_Idle_Screen(void) {
    char buf[16];
    lcd_clear();
    HAL_Delay(2);

    lcd_put_cur(0, 0);
    sprintf(buf, "Slots: %d/4", car_count);
    lcd_send_string(buf);

    lcd_put_cur(1, 0);
    lcd_send_string("READY");
}

// HÃ m lÆ°u mÃ£ tháº» khi xe Ä‘i VÃ€O
void Save_Card(uint8_t *id) {
    for (int i = 0; i < 4; i++) {
        // TÃ¬m vá»‹ trÃ­ trá»‘ng (mang giÃ¡ trá»‹ 0)
        if (parked_uids[i][0] == 0 && parked_uids[i][1] == 0 &&
            parked_uids[i][2] == 0 && parked_uids[i][3] == 0) {
            parked_uids[i][0] = id[0]; parked_uids[i][1] = id[1];
            parked_uids[i][2] = id[2]; parked_uids[i][3] = id[3];
            break;
        }
    }
}

// HÃ m kiá»ƒm tra tháº» khi xe Ä‘i RA (VÃ  xÃ³a dá»¯ liá»‡u náº¿u Ä‘Ãºng)
int Check_And_Remove_Card(uint8_t *id) {
    for (int i = 0; i < 4; i++) {
        // Náº¿u tháº» khá»›p vá»›i dá»¯ liá»‡u Ä‘Ã£ lÆ°u
        if (parked_uids[i][0] == id[0] && parked_uids[i][1] == id[1] &&
            parked_uids[i][2] == id[2] && parked_uids[i][3] == id[3]) {
            // XÃ³a tháº» khá»i bá»™ nhá»›
            parked_uids[i][0] = 0; parked_uids[i][1] = 0;
            parked_uids[i][2] = 0; parked_uids[i][3] = 0;
            return 1; // Há»£p lá»‡
        }
    }
    return 0; // Tháº» khÃ´ng há»£p lá»‡
}
/* USER CODE END 0 */

int main(void)
{
  HAL_Init();
  SystemClock_Config();

  MX_GPIO_Init();
  MX_SPI1_Init();
  MX_TIM2_Init();
  MX_I2C1_Init();

  /* USER CODE BEGIN 2 */
  lcd_init(&hi2c1);
  MFRC522_Init(&rfID);
  HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1);

  Set_Servo_Angle(&htim2, TIM_CHANNEL_1, 0);

  // CÃ²i kÃªu bÃ­p ngáº¯n bÃ¡o hiá»‡u sáºµn sÃ ng
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);
  HAL_Delay(150);
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

  Update_Idle_Screen();
  /* USER CODE END 2 */

  while (1)
  {
    switch (currentState)
    {
        case IDLE_STATE:
            // ---------------- LUá»’NG XE VÃ€O (Kiá»ƒm tra IR1) ----------------
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_RESET)
            {
                if (car_count >= 4) {
                    lcd_clear(); HAL_Delay(2);
                    lcd_put_cur(0, 0); lcd_send_string("PARKING FULL");

                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);
                    HAL_Delay(1500);
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

                    while(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_RESET) { HAL_Delay(100); }
                    Update_Idle_Screen();
                }
                else {
                    lcd_clear(); HAL_Delay(2);
                    lcd_put_cur(0, 0); lcd_send_string("WELCOME");
                    lcd_put_cur(1, 0); lcd_send_string("PUT CARD");

                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);
                    HAL_Delay(50);
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

                    currentState = ENTRY_WAIT_RFID;
                }
            }
            // ---------------- LUá»’NG XE RA (Kiá»ƒm tra IR2) ----------------
            else if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET)
            {
                if (car_count == 0) {
                    // Lá»—i logic: bÃ£i trá»‘ng nhÆ°ng láº¡i cÃ³ xe muá»‘n ra
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);
                    HAL_Delay(1500); // BÃ­p dÃ i
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

                    while(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET) { HAL_Delay(100); }
                }
                else {
                    lcd_clear(); HAL_Delay(2);
                    lcd_put_cur(0, 0); lcd_send_string("CHECK OUT");
                    lcd_put_cur(1, 0); lcd_send_string("PUT CARD");

                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);
                    HAL_Delay(50); // BÃ­p nháº¹
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

                    currentState = EXIT_WAIT_RFID;
                }
            }
            break;

        /* ================= CÃC TRáº NG THÃI LUá»’NG VÃ€O ================= */
        case ENTRY_WAIT_RFID:
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_SET) {
                Update_Idle_Screen();
                currentState = IDLE_STATE;
            }

            if (MFRC522_RequestA(&rfID, uid) == 0 && MFRC522_Anticoll(&rfID, uid) == 0)
            {
                Save_Card(uid); // LÆ°u tháº» vÃ o bá»™ nhá»›

                lcd_clear(); HAL_Delay(2);
                lcd_put_cur(0, 0); lcd_send_string("ALLOWED");

                HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET); HAL_Delay(100);
                HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET); HAL_Delay(100);
                HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET); HAL_Delay(100);
                HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

                Set_Servo_Angle(&htim2, TIM_CHANNEL_1, 90);
                currentState = ENTRY_PASS_IR1;
            }
            break;

        case ENTRY_PASS_IR1:
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_SET)
            {
                lcd_clear(); HAL_Delay(2);
                lcd_put_cur(0, 0); lcd_send_string("DRIVING IN....");
                currentState = ENTRY_WAIT_IR2;
            }
            break;

        case ENTRY_WAIT_IR2:
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET)
            {
                while(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_RESET) { HAL_Delay(50); }

                Set_Servo_Angle(&htim2, TIM_CHANNEL_1, 0);
                if (car_count < 4) car_count++;

                lcd_clear(); HAL_Delay(2);
                lcd_put_cur(0, 0); lcd_send_string("GATE CLOSED");

                HAL_Delay(2000);
                Update_Idle_Screen();
                currentState = IDLE_STATE;
            }
            break;

        /* ================= CÃC TRáº NG THÃI LUá»’NG RA ================= */
        case EXIT_WAIT_RFID:
            // Náº¿u xe lÃ¹i láº¡i vÃ o háº§m, khÃ´ng ra ná»¯a
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_SET) {
                Update_Idle_Screen();
                currentState = IDLE_STATE;
            }

            if (MFRC522_RequestA(&rfID, uid) == 0 && MFRC522_Anticoll(&rfID, uid) == 0)
            {
                if (Check_And_Remove_Card(uid) == 1) {
                    // Tháº» há»£p lá»‡
                    lcd_clear(); HAL_Delay(2);
                    lcd_put_cur(0, 0); lcd_send_string("GOODBYE!");

                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET); HAL_Delay(100);
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET); HAL_Delay(100);
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET); HAL_Delay(100);
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

                    Set_Servo_Angle(&htim2, TIM_CHANNEL_1, 90);
                    currentState = EXIT_PASS_IR2;
                } else {
                    // Tháº» khÃ´ng há»£p lá»‡ / ChÆ°a Ä‘Äƒng kÃ½ lÃºc vÃ o
                    lcd_clear(); HAL_Delay(2);
                    lcd_put_cur(0, 0); lcd_send_string("INVALID CARD");

                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_SET);
                    HAL_Delay(1500); // CÃ²i hÃº dÃ i liÃªn tá»¥c
                    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);

                    // Quay láº¡i yÃªu cáº§u quáº¹t tháº»
                    lcd_clear(); HAL_Delay(2);
                    lcd_put_cur(0, 0); lcd_send_string("CHECK OUT");
                    lcd_put_cur(1, 0); lcd_send_string("PUT CARD");
                    HAL_Delay(500); // Chá»‘ng spam tháº»
                }
            }
            break;

        case EXIT_PASS_IR2:
            // Chá» xe qua khá»i cáº£m biáº¿n IR2
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_1) == GPIO_PIN_SET)
            {
                lcd_clear(); HAL_Delay(2);
                lcd_put_cur(0, 0); lcd_send_string("DRIVING OUT....");
                currentState = EXIT_WAIT_IR1;
            }
            break;

        case EXIT_WAIT_IR1:
            // Äá»£i xe ra tá»›i cá»•ng vÃ  Ä‘i qua háº³n IR1 (PB0)
            if (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_RESET)
            {
                while(HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_0) == GPIO_PIN_RESET) { HAL_Delay(50); }

                Set_Servo_Angle(&htim2, TIM_CHANNEL_1, 0);
                if (car_count > 0) car_count--;

                lcd_clear(); HAL_Delay(2);
                lcd_put_cur(0, 0); lcd_send_string("GATE CLOSED");

                HAL_Delay(2000);
                Update_Idle_Screen();
                currentState = IDLE_STATE;
            }
            break;
    }

    HAL_Delay(50);
  }
}

/**
  * @brief Cáº¥u hÃ¬nh Clock lÃªn 100MHz cho STM32F411CEU6
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 12;
  RCC_OscInitStruct.PLL.PLLN = 96;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  HAL_RCC_OscConfig(&RCC_OscInitStruct);

  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
  HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3);
}

/**
  * @brief CÃ¡c hÃ m khá»Ÿi táº¡o cáº¥u hÃ¬nh SPI, TIM2, I2C1, GPIO giá»¯ nguyÃªn nhÆ° cÅ©
  */
static void MX_SPI1_Init(void)
{
  hspi1.Instance = SPI1;
  hspi1.Init.Mode = SPI_MODE_MASTER;
  hspi1.Init.Direction = SPI_DIRECTION_2LINES;
  hspi1.Init.DataSize = SPI_DATASIZE_8BIT;
  hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
  hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
  hspi1.Init.NSS = SPI_NSS_SOFT;
  hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_64;
  hspi1.Init.FirstBit = SPI_FIRSTBIT_MSB;
  hspi1.Init.TIMode = SPI_TIMODE_DISABLE;
  hspi1.Init.CRCCalculation = SPI_CRCCALCULATION_DISABLE;
  HAL_SPI_Init(&hspi1);
}

static void MX_TIM2_Init(void)
{
  TIM_OC_InitTypeDef sConfigOC = {0};

  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 999;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 1999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  HAL_TIM_PWM_Init(&htim2);

  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 0;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  HAL_TIM_PWM_ConfigChannel(&htim2, &sConfigOC, TIM_CHANNEL_1);
  HAL_TIM_MspPostInit(&htim2);
}

static void MX_I2C1_Init(void)
{
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 100000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
}

static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};

  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();

  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_3|GPIO_PIN_4, GPIO_PIN_SET);
  GPIO_InitStruct.Pin = GPIO_PIN_3|GPIO_PIN_4;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_2, GPIO_PIN_RESET);
  GPIO_InitStruct.Pin = GPIO_PIN_2;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_0|GPIO_PIN_1;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

  GPIO_InitStruct.Pin = GPIO_PIN_6|GPIO_PIN_7;
  GPIO_InitStruct.Mode = GPIO_MODE_AF_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_VERY_HIGH;
  GPIO_InitStruct.Alternate = GPIO_AF4_I2C1;
  HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);
}

void Error_Handler(void)
{
  while (1) {}
}
