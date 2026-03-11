/**
 * @file    ApplicationCode.c
 * @brief   Lab 7 – Vehicle Control System (Shared Resources)
 * @author	Ashwin Fernandez
 *
 * Five RTOS tasks:
 *   1. SpeedSetpoint_Task    – semaphore from button ISR; one-shot timer for long-press detection; mutex on speedData
 *   2. VehicleDirection_Task – osDelay 10 ms; gyro read; mutex on dirData
 *   3. VehicleMonitor_Task   – event flags from tasks 1 & 2; checks limits/violations
 *   4. LEDOutput_Task        – event flags from task 3; drives LEDs
 *   5. LCDDisplay_Task       – osDelay 250 ms; mutex reads; updates LCD
 *
 * Extra credit: direction shown as an arrow (either 0, +- 45, or +- 90 degrees)
 *
 * Long-press detection: the ISR posts the semaphore on BOTH edges. In the
 * task the actual GPIO pin state is read after acquiring the semaphore so
 * it is always known whether it was a press or a release edge. On press, the
 * one-shot timer is armed. On release the timer is stopped and checked whether
 * the latch flag was set; if yes -> long press -> decrement speed, else ->
 * increment speed.
 */

#include "ApplicationCode.h"
#include <math.h>   // sinf, cosf for extra-credit arrow drawing

/* @brief Reference to the LTDC framebuffer defined in LCD_Driver.c. */
extern uint16_t frameBuffer[LCD_PIXEL_WIDTH * LCD_PIXEL_HEIGHT];

/* @brief Current speed setpoint state. Protected by speedMutex. */
static SpeedSetpointData_t speedData = {0U, 0U, 0U};

/* @brief Current vehicle direction state. Protected by directionMutex. */
static VehicleDirectionData_t dirData = {
    .direction = DIR_STRAIGHT,
    .left_turns = 0U,
    .right_turns = 0U,
    .collision_alert = false
};



/* @brief Semaphore posted by the button ISR on each edge. */
static osSemaphoreId_t buttonSemaphore;

/* @brief Mutex protecting speedData. */
static osMutexId_t speedMutex;

/* @brief Mutex protecting dirData. */
static osMutexId_t directionMutex;

/* @brief Event flags shared between SpeedSetpoint, VehicleDirection and VehicleMonitor. */
static osEventFlagsId_t vehicleMonitorFlags;

/* @brief Event flags shared between VehicleMonitor and LEDOutput. */
static osEventFlagsId_t ledOutputFlags;

/* @brief One-shot timer used to detect long button presses. */
static osTimerId_t      buttonHoldTimer;



/* @brief Set to true by buttonHold_timer_callback when the button is held for
 * BUTTON_LONG_PRESS_MS; cleared by SpeedSetpoint_Task on press.
 */
static volatile bool buttonLongPressDetected = false;



/****************************************************************************/
/******************** Task attributes ***************************************/
/****************************************************************************/

/** @brief RTOS thread attributes for SpeedSetpoint_Task. */
static const osThreadAttr_t speedTask_attr = {
    .name = "SpeedSetpoint",
    .stack_size = SPEED_TASK_STACK_WORDS * sizeof(uint32_t),
    .priority = osPriorityNormal
};

/** @brief RTOS thread attributes for VehicleDirection_Task. */
static const osThreadAttr_t dirTask_attr = {
    .name = "VehicleDir",
    .stack_size = DIR_TASK_STACK_WORDS * sizeof(uint32_t),
    .priority = osPriorityNormal
};

/** @brief RTOS thread attributes for VehicleMonitor_Task. */
static const osThreadAttr_t monitorTask_attr = {
    .name = "VehicleMonitor",
    .stack_size = MONITOR_TASK_STACK_WORDS * sizeof(uint32_t),
    .priority = osPriorityAboveNormal
};

/** @brief RTOS thread attributes for LEDOutput_Task. */
static const osThreadAttr_t ledTask_attr = {
    .name = "LEDOutput",
    .stack_size = LED_TASK_STACK_WORDS * sizeof(uint32_t),
    .priority = osPriorityNormal
};

/** @brief RTOS thread attributes for LCDDisplay_Task. */
static const osThreadAttr_t lcdTask_attr = {
    .name = "LCDDisplay",
    .stack_size = LCD_TASK_STACK_WORDS * sizeof(uint32_t),
    .priority = osPriorityBelowNormal
};



/* @brief Initializes all hardware peripherals, OS objects, and tasks.
 * @note Initializes the LCD, configures buttons/LEDs, creates the
 * semaphore, mutexes, event flag groups, one-shot timer, and all five
 * RTOS tasks.
 * @params None
 * @returns None
 */
void ApplicationInit(void)
{
    /* Initialize LCD hardware */
    LTCD__Init();
    LTCD_Layer_Init(0);

    /* Initialize button, led hardware */
    configure_button();
    configure_green_led();
    configure_red_led();

    /* Semaphore: max count 2 so one press + one release can buffer while
     * the task is processing the previous pair. Starts empty. */
    buttonSemaphore = osSemaphoreNew(2U, 0U, NULL);
    if (buttonSemaphore == NULL) {
    	while (1);
    }

    speedMutex = osMutexNew(NULL);
    if (speedMutex == NULL) {
    	while (1);
    }

    directionMutex = osMutexNew(NULL);
    if (directionMutex == NULL) {
    	while (1);
    }

    vehicleMonitorFlags = osEventFlagsNew(NULL);
    if (vehicleMonitorFlags == NULL) {
    	while (1);
    }

    ledOutputFlags = osEventFlagsNew(NULL);
    if (ledOutputFlags == NULL) {
    	while (1);
    }

    buttonHoldTimer = osTimerNew(buttonHold_timer_callback, osTimerOnce, NULL, NULL);
    if (buttonHoldTimer == NULL) {
    	while (1);
    }

    /* Create tasks */
    if (osThreadNew(SpeedSetpoint_Task, NULL, &speedTask_attr) == NULL) {
    	while (1);
    }
    if (osThreadNew(VehicleDirection_Task, NULL, &dirTask_attr) == NULL) {
    	while (1);
    }
    if (osThreadNew(VehicleMonitor_Task, NULL, &monitorTask_attr) == NULL) {
    	while (1);
    }
    if (osThreadNew(LEDOutput_Task, NULL, &ledTask_attr) == NULL) {
    	while (1);
    }
    if (osThreadNew(LCDDisplay_Task, NULL, &lcdTask_attr) == NULL) {
    	while (1);
    }
}


/****************************************************************************/
/*************************** Helper functions *******************************/
/****************************************************************************/

/*@brief Fills a rectangular region of the framebuffer with a solid color.
 * @param x Left edge of the rectangle (pixels).
 * @param y Top edge of the rectangle (pixels).
 * @param w Width of the rectangle (pixels).
 * @param h Height of the rectangle (pixels).
 * @param color RGB565 fill color.
 */
static void clear_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (x >= LCD_PIXEL_WIDTH || y >= LCD_PIXEL_HEIGHT) {
    	return;
    }
    if ((uint32_t)x + w > LCD_PIXEL_WIDTH)  {
    	w = (uint16_t)(LCD_PIXEL_WIDTH  - x);
    }
    if ((uint32_t)y + h > LCD_PIXEL_HEIGHT) {
    	h = (uint16_t)(LCD_PIXEL_HEIGHT - y);
    }

    for (uint16_t row = 0U; row < h; row++) {
        for (uint16_t col = 0U; col < w; col++) {
            frameBuffer[(uint32_t)(y + row) * LCD_PIXEL_WIDTH + (x + col)] = color;
        }
    }
}

/*@brief Writes a single pixel with bounds checking.
 * @param x Pixel X coordinate.
 * @param y Pixel Y coordinate.
 * @param color RGB565 color.
 */
static inline void safe_pixel(int16_t x, int16_t y, uint16_t color)
{
    if (x >= 0 && x < (int16_t)LCD_PIXEL_WIDTH && y >= 0 && y < (int16_t)LCD_PIXEL_HEIGHT)
    {
        frameBuffer[(uint32_t)y * LCD_PIXEL_WIDTH + (uint32_t)x] = color;
    }
}

/*@brief Draws a thick line between two points.
 * @param x0 Start X coordinate.
 * @param y0 Start Y coordinate.
 * @param x1 End X coordinate.
 * @param y1 End Y coordinate.
 * @param color RGB565 line color.
 */
static void draw_line_thick(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint16_t color)
{
    int16_t dx  =  (int16_t)((x1 - x0) < 0 ? -(x1 - x0) : (x1 - x0));
    int16_t dy  = -(int16_t)((y1 - y0) < 0 ? -(y1 - y0) : (y1 - y0));

    int16_t sx  = (x0 < x1) ? 1 : -1;
    int16_t sy  = (y0 < y1) ? 1 : -1;

    int16_t err = dx + dy;

    int16_t cx  = x0;
    int16_t cy  = y0;

    while (1) {
        safe_pixel(cx, cy, color);
        safe_pixel(cx + 1, cy, color);
        safe_pixel(cx, cy + 1, color);
        safe_pixel(cx - 1, cy, color);
        safe_pixel(cx, cy - 1, color);

        if (cx == x1 && cy == y1) {
        	break;
        }

        int16_t e2 = 2 * err;

        if (e2 >= dy) {
        	err += dy;
        	cx += sx;
        }
        if (e2 <= dx) {
        	err += dx;
        	cy += sy;
        }
    }
}

/*@brief Draws a filled arrowhead triangle at the tip of the direction arrow.
 * @param tipX X coordinate of the arrow tip.
 * @param tipY Y coordinate of the arrow tip.
 * @param dx Normalized X component of the arrow direction.
 * @param dy Normalized Y component of the arrow direction.
 * @param size Half-width of the arrowhead base in pixels.
 * @param color RGB565 color.
 */
static void draw_arrowhead(int16_t tipX, int16_t tipY, float dx, float dy, int16_t size, uint16_t color)
{
    /* Base center is 'size' pixels back from tip along the arrow shaft */
    int16_t baseCX = tipX - (int16_t)(dx * (float)size);
    int16_t baseCY = tipY - (int16_t)(dy * (float)size);

    /* Base corners: base center +/- perpendicular vector (-dy, dx) */
    int16_t b1x = baseCX - (int16_t)((-dy) * (float)size);
    int16_t b1y = baseCY - (int16_t)(( dx) * (float)size);
    int16_t b2x = baseCX + (int16_t)((-dy) * (float)size);
    int16_t b2y = baseCY + (int16_t)(( dx) * (float)size);

    /* Fill triangle using lines from tip to each base point */
    int16_t steps = size * 2;
    for (int16_t i = 0; i <= steps; i++) {
        float   t  = (float)i / (float)steps;
        int16_t bx = (int16_t)((float)b1x + t * (float)(b2x - b1x));
        int16_t by = (int16_t)((float)b1y + t * (float)(b2y - b1y));
        draw_line_thick(tipX, tipY, bx, by, color);
    }
}

/*@brief Draws a white arrow showing the current vehicle direction (extra credit).
 * @param dir Current classified vehicle direction.
 */
static void draw_direction_line(VehicleDirection_t dir)
{
    /* Map direction to angle in degrees clockwise from north (screen up) */
    float angle_deg;
    switch (dir) {
        case DIR_SLIGHT_LEFT:
        	angle_deg = -45.0f;
        	break;
        case DIR_HARD_LEFT:
        	angle_deg = -90.0f;
        	break;
        case DIR_SLIGHT_RIGHT:
        	angle_deg = 45.0f;
        	break;
        case DIR_HARD_RIGHT:
        	angle_deg = 90.0f;
        	break;
        default:
        	angle_deg = 0.0f;
        	break;
    }

    /* Convert to radians.
     * cosf is negated because screen Y increases downward, so 0 deg -> up. */
    float rad =  angle_deg * 3.14159265f / 180.0f;

    float dx  =  sinf(rad);   /* positive = right on screen */
    float dy  = -cosf(rad);   /* negative = up on screen    */

    int16_t cx  = (int16_t)DIR_LINE_CX;
    int16_t cy  = (int16_t)DIR_LINE_CY;
    int16_t len = (int16_t)DIR_LINE_LEN;

    /* Tail (opposite of pointing direction) and tip */
    int16_t x0 = cx - (int16_t)(dx * (float)len);
    int16_t y0 = cy - (int16_t)(dy * (float)len);
    int16_t x1 = cx + (int16_t)(dx * (float)len);
    int16_t y1 = cy + (int16_t)(dy * (float)len);

    draw_line_thick(x0, y0, x1, y1, LCD_COLOR_LINE_WHITE);
    draw_arrowhead(x1, y1, dx, dy, 8, LCD_COLOR_LINE_WHITE);
}


/*@brief One-shot timer callback that latches the long-press detected flag.
 *@Note Fires BUTTON_LONG_PRESS_MS after a button press if not yet released.
 * Sets buttonLongPressDetected so SpeedSetpoint_Task decrements speed
 * on the next release edge.
 * @param arg Unused timer argument.
 * @return None
 */
void buttonHold_timer_callback(void *arg)
{
    (void)arg;
    buttonLongPressDetected = true;
}


/* @brief HAL EXTI callback which posts buttonSemaphore on every button edge.
 * @Note Called by the HAL on both rising (press) and falling (release) edges of
 * the user button.
 * @param GPIO_Pin The GPIO pin mask that triggered the interrupt.
 * @return None
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
    if (GPIO_Pin == USER_BUTTON_PIN)
    {
        osSemaphoreRelease(buttonSemaphore);
    }
}

//////////////		 Task 1     	//////////////
/*@brief Determines speed increment or decrement from button press duration.
 *@Note Pends on buttonSemaphore. Reads the actual GPIO pin state to
 * determine press from release. On press, it arms the one-shot hold
 * timer. On release, evaluates long vs short press and updates speedData
 * under speedMutex, then posts VM_FLAG_SPEED_UPDATED.
 *
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void SpeedSetpoint_Task(void *arg)
{
    (void)arg;

    while (1)
    {
        /* Single pend point */
        osStatus_t s = osSemaphoreAcquire(buttonSemaphore, osWaitForever);
        if (s != osOK) {
        	continue;
        }

        /* Read actual pin state */
        bool pressed = (HAL_GPIO_ReadPin(USER_BUTTON_PORT, USER_BUTTON_PIN) == GPIO_PIN_SET);

        if (pressed) {
            /* Press edge: clear latch and arm the hold timer */
            buttonLongPressDetected = false;
            osTimerStart(buttonHoldTimer, BUTTON_LONG_PRESS_MS);
        }

        else {
            /* Release edge: stop timer and evaluate press duration */
            osTimerStop(buttonHoldTimer);

            /* Read/modify struct and release quickly.*/
            osMutexAcquire(speedMutex, osWaitForever);

            if (buttonLongPressDetected) {
                /* Long press -> decrement speed*/
                speedData.speed_decrements++;
                if (speedData.speed_mph >= SPEED_DECREMENT_MPH) {
                    speedData.speed_mph -= (uint16_t)SPEED_DECREMENT_MPH;
                }
                else {
                    speedData.speed_mph = 0U;
                }
            }
            else {
                /* Short press -> increment speed
                 * Cap prevents uint16_t overflow and keeps LCD to 3 digits. */
                speedData.speed_increments++;
                if (speedData.speed_mph + SPEED_INCREMENT_MPH <= SPEED_CAP_MPH) {
                    speedData.speed_mph += (uint16_t)SPEED_INCREMENT_MPH;
                }
            }

            osMutexRelease(speedMutex);

            /* Notify Vehicle Monitor of the speed change */
            osEventFlagsSet(vehicleMonitorFlags, (uint32_t)VM_FLAG_SPEED_UPDATED);
        }
    }
}

//////////////		 Task 2     	//////////////
/*@brief Samples the gyro at 100 Hz and classifies vehicle direction.
 *@Note Wakes from osDelay(GYRO_SAMPLE_PERIOD_MS). Reads the raw Y-axis velocity,
 * classifies it into VehicleDirection_t, tracks duration for the collision alert
 * and updates dirData under directionMutex. Posts VM_FLAG_DIRECTION_UPDATED only
 * when direction or alert state changes.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void VehicleDirection_Task(void *arg) {
     (void)arg;

     /* Gyro_Init() uses osDelay internally -> must run after scheduler start */
     Gyro_Init();

     VehicleDirection_t prevDir = DIR_STRAIGHT;
     bool prevAlert = false;
     bool wasTurning = false;
     uint32_t turnStartTick = 0U;

     /* Riemann sum integrator: accumulates angular position in degrees.
      * Angle[k] = Angle[k-1] + GyroVelocity[k] * sensitivity * dt */
     float anglePos = 0.0f;

     while (1)
     {
         /* Single pend point – 100 Hz periodic wake */
         osDelay(GYRO_SAMPLE_PERIOD_MS);

         /* Read raw velocity from gyro (signed 16-bit ADC counts) */
         int16_t rawVelocity = Gyro_Get_Velocity();

         /* Convert raw count to degrees/second using datasheet sensitivity.
          * L3GD20 at 500 dps full scale: 17.50 mdps/digit = 0.01750 dps/digit */
         float velocity_dps = (float)rawVelocity * GYRO_SENSITIVITY_DPS;

         /* Dead-band: zero out small velocities that are just noise/offset.
          * L3GD20 datasheet lists up to +/-15 dps offset at 500 dps FS.
          * 20 dps dead-band safely covers this. Hence, no integration on stationary board. */
         if (velocity_dps > -GYRO_DEADBAND_DPS && velocity_dps < GYRO_DEADBAND_DPS)
         {
             velocity_dps = 0.0f;
         }

         /* Riemann sum: Angle[k] = Angle[k-1] + velocity_dps * dt
          * Accumulates angular position in degrees from starting orientation. */
         anglePos += velocity_dps * GYRO_DT_SECONDS;

         /* Classify direction from integrated angular position.*/
         VehicleDirection_t newDir;

         if (anglePos > GYRO_HARD_POS_DEG)
         {
             newDir = DIR_HARD_RIGHT;
         }
         else if (anglePos > GYRO_SLIGHT_POS_DEG)
         {
             newDir = DIR_SLIGHT_RIGHT;
         }
         else if (anglePos < -GYRO_HARD_POS_DEG)
         {
             newDir = DIR_HARD_LEFT;
         }
         else if (anglePos < -GYRO_SLIGHT_POS_DEG)
         {
             newDir = DIR_SLIGHT_LEFT;
         }
         else if (fabsf(anglePos) < GYRO_STRAIGHT_HYSTERESIS_DEG)
         {
             /* Within hysteresis: straight */
             newDir = DIR_STRAIGHT;
         }
         /* Between hysteresis and slight threshold: hold previous
          * direction to prevent flickering at the boundary */
         else
         {
             newDir = prevDir;
         }

         /* Track continuous-turning duration for collision alert.*/
         bool isTurning = (newDir != DIR_STRAIGHT);
         if (isTurning && !wasTurning) {
             wasTurning = true;
             turnStartTick = osKernelGetTickCount();
         }
         else if (!isTurning) {
             wasTurning = false;
         }

         bool newAlert = wasTurning && ((osKernelGetTickCount() - turnStartTick) >= DIR_ALERT_TIME_MS);

         /* Only update shared data and notify monitor when something changed */
         if ((newDir != prevDir) || (newAlert != prevAlert)) {
             prevDir = newDir;
             prevAlert = newAlert;

             osMutexAcquire(directionMutex, osWaitForever);
             if (newDir != dirData.direction)
             {
                 if (newDir == DIR_SLIGHT_LEFT || newDir == DIR_HARD_LEFT) {
                     dirData.left_turns++;
                 }
                 else if (newDir == DIR_SLIGHT_RIGHT || newDir == DIR_HARD_RIGHT) {
                     dirData.right_turns++;
                 }
             }
             dirData.direction = newDir;
             dirData.collision_alert = newAlert;
             osMutexRelease(directionMutex);

             osEventFlagsSet(vehicleMonitorFlags, (uint32_t)VM_FLAG_DIRECTION_UPDATED);
         }
     }
 }
//////////////		 Task 3     	//////////////
/*@brief Monitors speed and direction limits and commands LED changes.
 *@Note Wakes on any bit in vehicleMonitorFlags (using osFlagsWaitAny). Reads
 * the relevant shared data under the appropriate mutex, evaluates limits/
 * violations, and posts LED_FLAG_GREEN_ON/OFF or LED_FLAG_RED_ON/OFF.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void VehicleMonitor_Task(void *arg)
{
    (void)arg;

    uint16_t localSpeed = 0U;
    VehicleDirection_t localDir = DIR_STRAIGHT;
    bool localAlert = false;

    bool prevGreenLED = false;
    bool prevRedLED   = false;

    while (1)
    {
        /* Single pend point –> wake on any flag from either input task.*/
        uint32_t flags = osEventFlagsWait(vehicleMonitorFlags, (uint32_t)(VM_FLAG_SPEED_UPDATED | VM_FLAG_DIRECTION_UPDATED), osFlagsWaitAny, osWaitForever);

        if (flags & osFlagsError) {
        	continue;
        }

        /* Update local speed cache if the speed flag arrived */
        if (flags & (uint32_t)VM_FLAG_SPEED_UPDATED)
        {
            osMutexAcquire(speedMutex, osWaitForever);
            localSpeed = speedData.speed_mph;
            osMutexRelease(speedMutex);
        }

        /* Update local direction and alert cache if the direction flag arrived */
        if (flags & (uint32_t)VM_FLAG_DIRECTION_UPDATED)
        {
            osMutexAcquire(directionMutex, osWaitForever);
            localDir = dirData.direction;
            localAlert = dirData.collision_alert;
            osMutexRelease(directionMutex);
        }

        /* Evaluate limits/violations local
         * Speed -> Green LED:
         * Direction violation -> Red LED: */
        bool isTurning = (localDir != DIR_STRAIGHT);
        bool speedViolation = (localSpeed > SPEED_MAX_LIMIT_MPH) || (isTurning && localSpeed > SPEED_TURN_LIMIT_MPH);
        bool dirViolation = localAlert;

        /* Post LED events when violation state changes */
        if (speedViolation != prevGreenLED) {
            prevGreenLED = speedViolation;
            osEventFlagsSet(ledOutputFlags, speedViolation ? (uint32_t)LED_FLAG_GREEN_ON : (uint32_t)LED_FLAG_GREEN_OFF);
        }

        if (dirViolation != prevRedLED) {
            prevRedLED = dirViolation;
            osEventFlagsSet(ledOutputFlags, dirViolation ? (uint32_t)LED_FLAG_RED_ON : (uint32_t)LED_FLAG_RED_OFF);
        }
    }
}

//////////////		 Task 4     	//////////////
/*@brief Controls the green and red LEDs based on event flags from VehicleMonitor.
 *@Note Wakes on any bit in ledOutputFlags (osFlagsWaitAny) and writes the
 * corresponding GPIO pin to SET or RESET.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void LEDOutput_Task(void *arg)
{
    (void)arg;

    while (1)
    {
        /* Single pend point */
        uint32_t flags = osEventFlagsWait(ledOutputFlags, (uint32_t)(LED_FLAG_GREEN_ON  | LED_FLAG_GREEN_OFF | LED_FLAG_RED_ON    | LED_FLAG_RED_OFF), osFlagsWaitAny, osWaitForever);

        if (flags & osFlagsError) {
        	continue;
        }

        if (flags & (uint32_t)LED_FLAG_GREEN_ON) {
            HAL_GPIO_WritePin(GREEN_LED_PORT, GREEN_LED_PIN, GPIO_PIN_SET);
        }
        if (flags & (uint32_t)LED_FLAG_GREEN_OFF) {
            HAL_GPIO_WritePin(GREEN_LED_PORT, GREEN_LED_PIN, GPIO_PIN_RESET);
        }
        if (flags & (uint32_t)LED_FLAG_RED_ON) {
            HAL_GPIO_WritePin(RED_LED_PORT, RED_LED_PIN, GPIO_PIN_SET);
        }
        if (flags & (uint32_t)LED_FLAG_RED_OFF) {
            HAL_GPIO_WritePin(RED_LED_PORT, RED_LED_PIN, GPIO_PIN_RESET);
        }
    }
}

//////////////		 Task 5     	//////////////
/*@brief Periodically refreshes the LCD with current speed and direction.
 *@Note Wakes via osDelay(LCD_UPDATE_PERIOD_MS). Reads speedData and dirData
 * under their each mutexes, then prints speed in mph and a direction line
 * outside the lock.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void LCDDisplay_Task(void *arg)
{
    (void)arg;

    /* One-time display setup */
    LCD_Clear(0, LCD_COLOR_DARK_GREY);
    LCD_SetFont(&Font16x24);
    LCD_SetTextColor(LCD_COLOR_WHITE);

    /* Static labels – drawn once */
    LCD_DisplayString(10U, 40U, "Speed:");
    LCD_DisplayString(10U, 130U, "Direction:");

    /* Cache previous values to detect changes and avoid unnecessary redraws */
    uint16_t lastSpeed = 0xFFFFU;
    VehicleDirection_t lastDir = (VehicleDirection_t)0xFFU;
    bool lastAlert = false;

    while (1)
    {
        /* Single pend point – 4 Hz periodic wake */
        osDelay(LCD_UPDATE_PERIOD_MS);

        /* Read speed – minimal lock */
        uint16_t localSpeed;
        osMutexAcquire(speedMutex, osWaitForever);
        localSpeed = speedData.speed_mph;
        osMutexRelease(speedMutex);

        /* Read direction – minimal lock */
        VehicleDirection_t localDir;
        bool localAlert;
        osMutexAcquire(directionMutex, osWaitForever);
        localDir = dirData.direction;
        localAlert = dirData.collision_alert;
        osMutexRelease(directionMutex);

        /* Update speed display only when value changes */
        if (localSpeed != lastSpeed)
        {
            lastSpeed = localSpeed;

            /* Erase previous value area */
            clear_rect(10U, 70U, 160U, 24U, LCD_COLOR_DARK_GREY);
            LCD_SetTextColor(LCD_COLOR_WHITE);

            /* LCD_DisplayNumber at x=10 uses 12 px/digit; 3 digits end at x=46 */
            LCD_DisplayNumber(10U, 70U, localSpeed);
            LCD_DisplayString(46U, 70U, " mph");
        }

        /* Update direction widget only when direction or alert changes */
        if ((localDir != lastDir) || (localAlert != lastAlert))
        {
            lastDir = localDir;
            lastAlert = localAlert;

            /* Erase the entire widget area before redrawing */
            clear_rect(DIR_LINE_CX - DIR_LINE_ERASE_W / 2U, DIR_LINE_CY - DIR_LINE_ERASE_H / 2U, DIR_LINE_ERASE_W, DIR_LINE_ERASE_H, LCD_COLOR_DARK_GREY);


            draw_direction_line(localDir);

            const char * const labels[] = {
                "Straight  ",   /* DIR_STRAIGHT     */
                "Slight L  ",   /* DIR_SLIGHT_LEFT  */
                "Hard Left ",   /* DIR_HARD_LEFT    */
                "Slight R  ",   /* DIR_SLIGHT_RIGHT */
                "Hard Right"    /* DIR_HARD_RIGHT   */
            };

            uint16_t labelY = DIR_LINE_CY + DIR_LINE_LEN + 8U;
            clear_rect(10U, labelY, 220U, 24U, LCD_COLOR_DARK_GREY);
            LCD_SetTextColor(LCD_COLOR_WHITE);
            LCD_DisplayString(10U, labelY, (char *)labels[(uint8_t)localDir]);
        }
    }
}



/**
 * @brief Configures the GPIO pin used for the red LED.
 *
 * This function enables the GPIO clock and configures the
 * red LED pin as a push-pull output.
 */
void configure_red_led(void)
{
    __HAL_RCC_GPIOG_CLK_ENABLE();					/* Enable the clock for GPIOG peripheral */
    GPIO_InitTypeDef GPIO_InitStruct = {0};			/* GPIO structure */
    GPIO_InitStruct.Pin = RED_LED_PIN;				/* Pin number for red LED */
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;		/* Output as push-pull */
    GPIO_InitStruct.Pull = GPIO_NOPULL;				/* No pull-up/pull-down resistors */
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;	/* Low frequency sufficient for LED */
    HAL_GPIO_Init(RED_LED_PORT, &GPIO_InitStruct);	/* Initialize the GPIO pin */
}

/**
 * @brief Configures the GPIO pin used for the green LED.
 *
 * This function enables the GPIO clock and configures the
 * green LED pin as a push-pull output.
 */


void configure_green_led(void)
{
    __HAL_RCC_GPIOG_CLK_ENABLE();
    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = GREEN_LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(GREEN_LED_PORT, &GPIO_InitStruct);
}


// Step 1
/**
 * @brief Configures the GPIO pin used for the User Button.
 *
 * This function enables the GPIO clock and configures the
 * User Button pin as an external interrupt on Rising and
 * Falling edge.
 */
void configure_button(void)
{
    __HAL_RCC_GPIOA_CLK_ENABLE();
    GPIO_InitTypeDef buttonConfig = {0};
    buttonConfig.Pin  = GPIO_PIN_0;
    buttonConfig.Mode = GPIO_MODE_IT_RISING_FALLING;	/* Interrupt on both rising and falling edges */
    buttonConfig.Pull = GPIO_PULLDOWN;
    buttonConfig.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(GPIOA, &buttonConfig);

    /* Explicit calls as said in instructions below */
    HAL_NVIC_SetPriority(EXTI0_IRQn, BUTTON_IRQ_PRIORITY, 0U);
    HAL_NVIC_EnableIRQ(EXTI0_IRQn);
}

