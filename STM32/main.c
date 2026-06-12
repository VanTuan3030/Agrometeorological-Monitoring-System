#include "main.h"
#include "SX1278.h"
#include <stdio.h>
#include <string.h>

/* --- CẤU HÌNH NGOẠI VI --- */
ADC_HandleTypeDef hadc1;
SPI_HandleTypeDef hspi1;
SX1278_hw_t LoRa_HW;
SX1278_t LoRa;

/* --- BIẾN DỮ LIỆU CẢM BIẾN --- */
volatile uint32_t wind_pulse_count = 0;   // Đếm tổng số xung gió trong 20 giây
volatile uint32_t rain_pulse_count = 0;   // Đếm tổng số xung mưa trong 20 giây
volatile uint32_t t_prev_speed = 0, t_prev_rain = 0;
uint32_t t_prev_lora_tx = 0;
uint8_t rxControl[4];

/* --- NGUYÊN MẪU HÀM --- */
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_ADC1_Init(void);
static void MX_SPI1_Init(void);
uint32_t ADC_Read_Smooth(uint32_t channel);

/* --- HÀM XỬ LÝ NGẮT: ĐẾM XUNG TÍCH LŨY THỜI GIAN THỰC --- */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin) {
    uint32_t t_now = HAL_GetTick();
    if(GPIO_Pin == GPIO_PIN_3) { // Ngắt cảm biến tốc độ gió (PA3)
        if(t_now - t_prev_speed > 15) {
            wind_pulse_count++;
            t_prev_speed = t_now;
        }
    }
    if(GPIO_Pin == GPIO_PIN_0) { // Ngắt cảm biến lượng mưa (PB0)
        if(t_now - t_prev_rain > 500) {
            rain_pulse_count++;
            t_prev_rain = t_now;
        }
    }
}

/* --- CHƯƠNG TRÌNH CHÍNH --- */
int main(void) {
    /* Khởi tạo hệ thống */
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();
    MX_ADC1_Init();
    MX_SPI1_Init();
    HAL_ADCEx_Calibration_Start(&hadc1);

    /* Cấu hình phần cứng LoRa */
    LoRa_HW.spi = &hspi1;
    LoRa_HW.nss.port = GPIOA; LoRa_HW.nss.pin = GPIO_PIN_4;
    LoRa_HW.reset.port = GPIOB; LoRa_HW.reset.pin = GPIO_PIN_3;
    LoRa_HW.dio0.port = GPIOA; LoRa_HW.dio0.pin = GPIO_PIN_2;
    LoRa.hw = &LoRa_HW;

    /* Khởi tạo Chip LoRa SX1278 (ĐỒNG BỘ SF11 VÀ TĂNG CÔNG SUẤT PHÁT) */
    // - Đổi tham số thứ 3 thành SX1278_POWER_20DBM để đạt lực đẩy sóng mạnh nhất
    // - Đổi tham số thứ 4 thành SX1278_LORA_SF_11 để khớp tần số mở phổ với ESP8266
    SX1278_init(&LoRa, 433000000UL, SX1278_POWER_20DBM, SX1278_LORA_SF_11,
                SX1278_LORA_BW_125KHZ, SX1278_LORA_CR_4_5, SX1278_LORA_CRC_EN, 20);

    SX1278_SPIWrite(&LoRa, 0x39, 0x12);

    /* Thiết lập chế độ chờ nhận lệnh mặc định từ Gateway */
    SX1278_receive(&LoRa, 4, 0);

    while (1) {
        uint32_t t_now = HAL_GetTick();

        // =================================================================
        // 1. ĐIỀU KHIỂN RƠ-LE NGOẠI VI (NHẬN LỆNH TỪ APP)
        // =================================================================
        if (SX1278_available(&LoRa) > 0) {
            SX1278_read(&LoRa, rxControl, 4);
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, (rxControl[0] == 1) ? GPIO_PIN_RESET : GPIO_PIN_SET);
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, (rxControl[1] == 1) ? GPIO_PIN_RESET : GPIO_PIN_SET);
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, (rxControl[2] == 1) ? GPIO_PIN_RESET : GPIO_PIN_SET);
            HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, (rxControl[3] == 1) ? GPIO_PIN_RESET : GPIO_PIN_SET);
            SX1278_receive(&LoRa, 4, 0);
        }

        // =================================================================
        // 2. KHỐI TÍNH TOÁN DỮ LIỆU VÀ GỬI ĐI (ĐÚNG 20 GIÂY / LẦN)
        // =================================================================
        if (t_now - t_prev_lora_tx >= 20000) {
            t_prev_lora_tx = t_now;

            /* Tạm tắt ngắt để copy dữ liệu an toàn */
            __disable_irq();
            uint32_t current_wind_pulse = wind_pulse_count;
            uint32_t current_rain_pulse = rain_pulse_count;
            wind_pulse_count = 0;
            rain_pulse_count = 0;
            __enable_irq();

            float speed_kmh = (float)current_wind_pulse * 0.06786f;
            float rain_mmh  = (float)current_rain_pulse * 1168.2f;

            /* --- ĐỌC CẢM BIẾN PH ĐẤT (KÊNH ADC 0) --- */
            float ph = 0.0f;
            float v_ph = ((float)ADC_Read_Smooth(ADC_CHANNEL_0) / 4095.0f) * 3.3f;
            if      (v_ph < 0.05f)  ph = -1.0f;
            else if (v_ph < 0.35f)  ph = 8.0f;
            else if (v_ph <= 0.45f) ph = 7.5f;
            else if (v_ph <= 0.60f) ph = 7.0f;
            else if (v_ph <= 0.85f) ph = 6.5f;
            else if (v_ph <= 1.15f) ph = 6.0f;
            else if (v_ph <= 1.40f) ph = 5.5f;
            else if (v_ph <= 1.90f) ph = 5.0f;
            else if (v_ph <= 2.40f) ph = 4.5f;
            else if (v_ph <= 2.90f) ph = 4.0f;
            else                    ph = 3.5f;

            /* --- ĐỌC CẢM BIẾN ĐỘ ẨM ĐẤT (KÊNH ADC 1) --- */
            float moist = 0.0f;
            float v_moist = ((float)ADC_Read_Smooth(ADC_CHANNEL_1) / 4095.0f) * 3.3f;
            if      (v_moist < 0.05f)  moist = -1.0f;
            else if (v_moist < 0.30f)  moist = 10.0f;
            else if (v_moist <= 0.85f) moist = 20.0f;
            else if (v_moist <= 1.05f) moist = 30.0f;
            else if (v_moist <= 1.25f) moist = 35.0f;
            else if (v_moist <= 1.45f) moist = 40.0f;
            else if (v_moist <= 1.60f) moist = 45.0f;
            else if (v_moist <= 1.75f) moist = 50.0f;
            else if (v_moist <= 1.90f) moist = 55.0f;
            else if (v_moist <= 2.05f) moist = 60.0f;
            else if (v_moist <= 2.15f) moist = 65.0f;
            else if (v_moist <= 2.40f) moist = 70.0f;
            else if (v_moist <= 2.65f) moist = 75.0f;
            else                       moist = 80.0f;

            /* --- ĐÓNG GÓI TIN LORA (20 BYTES) --- */
            uint8_t txBuffer[20];
            float sensors[4] = {moist, ph, speed_kmh, rain_mmh};
            memcpy(txBuffer, sensors, 16);

            txBuffer[16] = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_15) == GPIO_PIN_RESET) ? 1 : 0;
            txBuffer[17] = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_14) == GPIO_PIN_RESET) ? 1 : 0;
            txBuffer[18] = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_13) == GPIO_PIN_RESET) ? 1 : 0;
            txBuffer[19] = (HAL_GPIO_ReadPin(GPIOB, GPIO_PIN_12) == GPIO_PIN_RESET) ? 1 : 0;

            /* SỬA QUAN TRỌNG: Đổi tham số cuối từ 200 lên 500 (Timeout 500ms).
               Vì gói tin SF11 truyền tốn nhiều thời gian chạy trên không trung hơn SF7,
               để 200ms cũ hàm sẽ bị thoát ngang gây lỗi truyền dữ liệu! */
            SX1278_transmit(&LoRa, txBuffer, 20, 500);

            /* Đưa thiết bị về lại trạng thái lắng nghe lệnh điều khiển */
            SX1278_receive(&LoRa, 4, 0);
        }
    }
}

/* --- HÀM ĐỌC ADC TRUNG BÌNH 10 LẦN MƯỢT MÀ --- */
uint32_t ADC_Read_Smooth(uint32_t channel) {
    uint32_t sum = 0;
    ADC_ChannelConfTypeDef sConfig = {0};
    sConfig.Channel = channel;
    sConfig.Rank = ADC_REGULAR_RANK_1;
    sConfig.SamplingTime = ADC_SAMPLETIME_239CYCLES_5;
    HAL_ADC_ConfigChannel(&hadc1, &sConfig);

    for(int i = 0; i < 10; i++) {
        HAL_ADC_Start(&hadc1);
        if (HAL_ADC_PollForConversion(&hadc1, 10) == HAL_OK) {
            sum += HAL_ADC_GetValue(&hadc1);
        }
        HAL_ADC_Stop(&hadc1);
    }
    return (sum / 10);
}

/* --- KHỞI TẠO CẤU HÌNH BỘ ĐỔI NGUỒN ADC1 --- */
static void MX_ADC1_Init(void) {
    hadc1.Instance = ADC1;
    hadc1.Init.ScanConvMode = ADC_SCAN_DISABLE;
    hadc1.Init.ContinuousConvMode = DISABLE;
    hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
    hadc1.Init.NbrOfConversion = 1;
    HAL_ADC_Init(&hadc1);
}

/* --- KHỞI TẠO CẤU HÌNH GIAO TIẾP SPI1 CHO LORA --- */
static void MX_SPI1_Init(void) {
    hspi1.Instance = SPI1;
    hspi1.Init.Mode = SPI_MODE_MASTER;
    hspi1.Init.BaudRatePrescaler = SPI_BAUDRATEPRESCALER_16;
    hspi1.Init.CLKPolarity = SPI_POLARITY_LOW;
    hspi1.Init.CLKPhase = SPI_PHASE_1EDGE;
    hspi1.Init.NSS = SPI_NSS_SOFT;
    HAL_SPI_Init(&hspi1);
}

/* --- KHỞI TẠO CÁC CHÂN CỦA KHỐI VÀO RA GPIO --- */
static void MX_GPIO_Init(void) {
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOB_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();
    __HAL_RCC_AFIO_CLK_ENABLE();

    __HAL_AFIO_REMAP_SWJ_NOJTAG();

    HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15, GPIO_PIN_SET);

    GPIO_InitStruct.Pin = GPIO_PIN_12|GPIO_PIN_13|GPIO_PIN_14|GPIO_PIN_15;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_4;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_3;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_2;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_3;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
    HAL_GPIO_Init(GPIOA, &GPIO_InitStruct);

    GPIO_InitStruct.Pin = GPIO_PIN_0;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
    HAL_GPIO_Init(GPIOB, &GPIO_InitStruct);

    HAL_NVIC_SetPriority(EXTI0_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);

    HAL_NVIC_SetPriority(EXTI3_IRQn, 1, 0);
    HAL_NVIC_EnableIRQ(EXTI3_IRQn);
}

/* --- CẤU HÌNH XUNG CLOCK HỆ THỐNG LÊN TẦN SỐ 72MHZ --- */
void SystemClock_Config(void) {
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLMUL = RCC_PLL_MUL9;
    HAL_RCC_OscConfig(&RCC_OscInitStruct);

    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;

    HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2);
}
