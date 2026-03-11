/**
 * @file	ApplicationCode.h
 * @brief	Lab 7 – Shared Resources
 * @author	Ashwin Fernandez
 *
 * Hardware used:
 *   - Push button	PA0 	for increasing speed -> ISR and semaphore
 *   - Gyro Y-axis	SPI5 	for vehicle direction
 *   - Green LED 	PG13	speeding alert
 *   - RED LED		PG14	direction alert
 *   - LCD 					for monitor vehicle status
 */

#ifndef INC_APPLICATIONCODE_H_
#define INC_APPLICATIONCODE_H_

#include "LCD_Driver.h"
#include "Gyro_Driver.h"
#include "cmsis_os.h"
#include "stm32f4xx_hal.h"
#include <stdbool.h>
#include <stdint.h>


/***************************************************/
/************** HARDWARE MACROS ********************/
/***************************************************/

/* @brief GPIO port for the green LED */
#define GREEN_LED_PORT			GPIOG

/* @brief GPIO pin for the green LED */
#define GREEN_LED_PIN			GPIO_PIN_13

/* @brief GPIO pin for the red LED */
#define RED_LED_PORT 			GPIOG

/* @brief GPIO pin for the red LED */
#define RED_LED_PIN				GPIO_PIN_14

/* @brief GPIO port for the user button */
#define USER_BUTTON_PORT		GPIOA

/* @brief GPIO pin for the user button */
#define USER_BUTTON_PIN			GPIO_PIN_0

/* @brief NVIC priority for EXTI0 (this has to be >= 5 for RTOS ISR-safe API calls). */
#define BUTTON_IRQ_PRIORITY		5U


/********************************************************/
/************** Display Color Macros ********************/
/********************************************************/

/* @brief dark grey LCD background color. */
#define LCD_COLOR_DARK_GREY		((uint16_t)0x3186U)

/* @brief white text and line color. */
#define LCD_COLOR_LINE_WHITE	((uint16_t)0xFFFFU)


/****************************************************************/
/************** Vehicle Speed Monitor Macros ********************/
/****************************************************************/

/* @brief Speed increment for each button press*/
#define SPEED_INCREMENT_MPH		5U

/* @brief Speed decrement for each LONG button press*/
#define SPEED_DECREMENT_MPH		5U

/* @brief Safety speed alert. Green LED lights when speed is above this limit. */
#define SPEED_MAX_LIMIT_MPH		75U

/* @brief Safe speed turning alert. Green LED lights when turning and speed is above this limit. */
#define SPEED_TURN_LIMIT_MPH	45U

/* @brief Max possible speed (just so things don't break). */
#define SPEED_CAP_MPH			999U




/****************************************************************/
/************** Button timing Macros ****************************/
/****************************************************************/

/* @brief Long press button hold time */
#define BUTTON_LONG_PRESS_MS	700U



/****************************************************************************/
/************** Direction alert and gyro Macros *****************************/
/****************************************************************************/


/* @brief Gyro sample period in ms */
#define GYRO_SAMPLE_PERIOD_MS	10U
///////////////////////////////////////////////////
///////////////////////////////////////////////////

/****************************************************************************/
/*************** EXTRA-CREDIT Attempt Macros (it works!) ********************/
/****************************************************************************/

/* @brief Sensitivity of L3GD20 at 500 dps full scale (degrees per digit).
   17.50 mdps/digit -> 0.0175 dps/digit */
#define GYRO_SENSITIVITY_DPS	0.01750f

/* @brief Sample period in seconds (100 Hz = 10 ms = 0.01 s) */
#define GYRO_DT_SECONDS			0.010f

/* @brief Angular position threshold for hard left or right turns.
   Board must rotate >30 degrees from neutral to to be a hard turn. */
#define GYRO_HARD_POS_DEG		30.0f

/* @brief Angular position threshold for slight left or right turns.
   Board must rotate >10 degrees from neutral to to be a slight turn. */
#define GYRO_SLIGHT_POS_DEG		10.0f

/* @brief Maximum angular position the integrator is allowed to accumulate (degrees).
 */
#define GYRO_MAX_ANGLE_DEG      90.0f

/*@brief Decay rate applied to anglePos each sample when board is stationary (deg/sample).
 * Integrator goes back towards zero when no rotation is detected.
 */
#define GYRO_DECAY_RATE_DEG     0.05f

/* @brief Dead-band for returning to straight: position must drop below
   this threshold (degrees) before direction resets to straight.
   Provides hysteresis to prevent oscillation near the threshold. */
#define GYRO_STRAIGHT_HYSTERESIS_DEG	5.0f
#define GYRO_DEADBAND_DPS				20.0f

/* @brief Turning duration alert (>5s). */
#define DIR_ALERT_TIME_MS				5000U

///////////////////////////////////////////////////
///////////////////////////////////////////////////


/****************************************************************************/
/******************** LCD UPDATE Macro **************************************/
/****************************************************************************/

/* @brief LCD refresh time in ms (4 Hz = 250 ms). */
#define LCD_UPDATE_PERIOD_MS    250U



/****************************************************************************/
/***************** Direction Line Macros ************************************/
/****************************************************************************/

/* @brief Center X coordinate of the direction line */
#define DIR_LINE_CX			120U

/* @brief Center Y coordinate of the direction line */
#define DIR_LINE_CY			210U

/* @brief Half-length of the direction arrow from the center */
#define DIR_LINE_LEN		40U

/* @brief Width of the erase (screen) rectangle around the direction line */
#define DIR_LINE_ERASE_W	110U

/* @brief Height of the erase (screen) rectangle around the direction line. */
#define DIR_LINE_ERASE_H	100U


/****************************************************************************/
/***************** Task Stack Size Macros ***********************************/
/****************************************************************************/

/* @brief Stack size in words for SpeedSetpoint_Task. */
#define SPEED_TASK_STACK_WORDS		256U

/* @brief Stack size in words for VehicleDirection_Task. */
#define DIR_TASK_STACK_WORDS 		256U

/* @brief Stack size in words for VehicleMonitor_Task. */
#define MONITOR_TASK_STACK_WORDS	256U

/* @brief Stack size in words for LEDOutput_Task. */
#define LED_TASK_STACK_WORDS		128U

/* @brief Stack size in words for LCDDisplay_Task.
   @Note Increase to 768 (2^9+2^8) to account for stack-heavy jobs. */
#define LCD_TASK_STACK_WORDS		768U



/****************************************************************************/
/***************** Shared Data Structures ***********************************/
/****************************************************************************/

/* @brief Stores the current vehicle speed and speed increment/decrement counters. */
typedef struct {
    uint16_t speed_mph;
    uint32_t speed_increments;	/**< Total number of speed increment events. */
    uint32_t speed_decrements;	/**< Total number of speed decrement events. */
} SpeedSetpointData_t;


/* @brief Structure for determining current rotational direction of the board.
   @Note Data from the raw gyro velocity reading and compared with GYRO_HARD_THRESHOLD
   and GYRO_SLIGHT_THRESHOLD.
 */
typedef enum {
    DIR_STRAIGHT = 0, 		/**< No significant rotation detected.           */
    DIR_SLIGHT_LEFT = 1, 	/**< Slow leftward rotation (slight turn left).  */
    DIR_HARD_LEFT = 2, 		/**< Fast leftward rotation (hard turn left).    */
    DIR_SLIGHT_RIGHT = 3, 	/**< Slow rightward rotation (slight turn right).*/
    DIR_HARD_RIGHT = 4 		/**< Fast rightward rotation (hard turn right).  */
} VehicleDirection_t;

/* @brief Stores the current vehicle direction state and turn counters.
   @Note Protected by directionMutex.
   Written by VehicleDirection_Task,
   read by VehicleMonitor_Task and LCDDisplay_Task.
 */
typedef struct {
    VehicleDirection_t direction;	/**< Current  direction. */
    uint32_t left_turns;     		/**< Total number of left-turn transitions. */
    uint32_t right_turns;     		/**< Total number of right-turn transitions. */
    bool collision_alert; 			/**< True when continuous turning exceeds DIR_ALERT_TIME_MS. */
} VehicleDirectionData_t;


/****************************************************************************/
/******************** Event Flag Enums **************************************/
/****************************************************************************/


/* @brief Event flag bits for the vehicleMonitorFlags.
   @Note Set by SpeedSetpoint_Task and VehicleDirection_Task to notify
   VehicleMonitor_Task of data changes. Both flags share one event group.
 */
typedef enum {
    VM_FLAG_SPEED_UPDATED = (1U << 0), 		/**< Speed setpoint data has changed.  */
    VM_FLAG_DIRECTION_UPDATED = (1U << 1)	/**< Vehicle direction data has changed. */
} VehicleMonitorFlags_t;

/* @brief Event flag bits for the ledOutputFlags group.
   @Note Set by VehicleMonitor_Task to control LED state transitions in
   LEDOutput_Task. A flag is posted only when the violation state changes.
 */
typedef enum {
    LED_FLAG_GREEN_ON = (1U << 0), /**< Activate the green speed-violation LED.    */
    LED_FLAG_GREEN_OFF = (1U << 1), /**< Deactivate the green speed-violation LED.  */
    LED_FLAG_RED_ON = (1U << 2), /**< Activate the red direction-violation LED.  */
    LED_FLAG_RED_OFF = (1U << 3)  /**< Deactivate the red direction-violation LED.*/
} LEDOutputFlags_t;


/****************************************************************************/
/******************** FUNCTION PROTOTYPES ***********************************/
/****************************************************************************/


/* @brief Initializes all hardware peripherals, OS objects, and tasks.
 * @note Initializes the LCD, configures buttons/LEDs, creates the
 * semaphore, mutexes, event flag groups, one-shot timer, and all five
 * RTOS tasks.
 * @params None
 * @returns None
 */
void ApplicationInit(void);



/*@brief Determines speed increment or decrement from button press duration.
 *@Note Pends on buttonSemaphore. Reads the actual GPIO pin state to
 * determine press from release. On press, it arms the one-shot hold
 * timer. On release, evaluates long vs short press and updates speedData
 * under speedMutex, then posts VM_FLAG_SPEED_UPDATED.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void SpeedSetpoint_Task(void *arg);



/*@brief Samples the gyro at 100 Hz and classifies vehicle direction.
 *@Note Wakes from osDelay(GYRO_SAMPLE_PERIOD_MS). Reads the raw Y-axis velocity,
 * classifies it into VehicleDirection_t, tracks duration for the collision alert
 * and updates dirData under directionMutex. Posts VM_FLAG_DIRECTION_UPDATED only
 * when direction or alert state changes.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void VehicleDirection_Task(void *arg);

/*@brief Monitors speed and direction limits and commands LED changes.
 *@Note Wakes on any bit in vehicleMonitorFlags (using osFlagsWaitAny). Reads
 * the relevant shared data under the appropriate mutex, evaluates limits/
 * violations, and posts LED_FLAG_GREEN_ON/OFF or LED_FLAG_RED_ON/OFF.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void VehicleMonitor_Task(void *arg);

/*@brief Controls the green and red LEDs based on event flags from VehicleMonitor.
 *@Note Wakes on any bit in ledOutputFlags (osFlagsWaitAny) and writes the
 * corresponding GPIO pin to SET or RESET.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void LEDOutput_Task(void *arg);

/*@brief Periodically refreshes the LCD with current speed and direction.
 *@Note Wakes via osDelay(LCD_UPDATE_PERIOD_MS). Reads speedData and dirData
 * under their each mutexes, then prints speed in mph and a direction line
 * outside the lock.
 * @param arg Unused task argument (pass NULL).
 * @return None
 */
void LCDDisplay_Task(void *arg);

/*@brief One-shot timer callback that latches the long-press detected flag.
 *@Note Fires BUTTON_LONG_PRESS_MS after a button press if not yet released.
 * Sets buttonLongPressDetected so SpeedSetpoint_Task decrements speed
 * on the next release edge.
 * @param arg Unused timer argument.
 * @return None
 */
void buttonHold_timer_callback(void *arg);

/* @brief HAL EXTI callback which posts buttonSemaphore on every button edge.
 * @Note Called by the HAL on both rising (press) and falling (release) edges of
 * the user button.
 * @param GPIO_Pin The GPIO pin mask that triggered the interrupt.
 * @return None
 */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin);

/*@brief Configures the green LED GPIO pin as a push-pull output. */
void configure_green_led(void);

/* @brief Configures the red LED GPIO pin as a push-pull output. */
void configure_red_led(void);

/*@brief Configures the user button GPIO pin as an EXTI interrupt source.*/
void configure_button(void);




#endif /* INC_APPLICATIONCODE_H_ */
