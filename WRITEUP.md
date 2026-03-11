## Is each task scheduled as expected? Explain.
Yes, all tasks are scheduled and working as expected. Please refer to ContextTable.png and EventsListTimeline.png. 

VehicleDirection_Task — Wakes via osDelay(10ms), at 100Hz. The ContextTable png shows 44 activations at 7.26% CPU, and the EventsListTimeline png confirms vTaskDelay xTicksToDelay=10 after every run on rows 185, 189, 193, etc... The Timeline shows the repeating red blocks at consistent ~9–10ms intervals exactly as designed.

LCDDisplay_Task — Yes. Wakes via osDelay(250ms), at 4Hz. The ContextTable png shows 8 activations at 12.95% CPU. Additionally, the EventsListTimeline png shows the large green 6ms block on the right side, showing with a full LCD update.

SpeedSetpoint_Task — Yes. Wakes only on button edges via semaphore posted by the ISR. The ContextTable png shows 3 activations and 0.53% CPU as the button was pressed a couple of times during the recording. Between presses it is fully blocked consuming zero CPU. In the EventsListTimeline png the SpeedSetpoint activations (orange blocks) appear near the VehicleMonitor task activation, which is correct since SpeedSetpoint posts the speed event flag that wakes VehicleMonitor.

VehicleMonitor_Task — Yes. Wakes via osEventFlagsWait with osFlagsWaitAny. The ContextTable png shows 1 activation (0.12% CPU, 554µs runtime), corresponding to the one button release that changed speed data. Since the task has priority osPriorityAboveNormal, it cuts the line and skips all other Normal tasks immediately on flag post which can be seen in the EventsListTimeline png as the purple VehicleMonitor block appearing directly after SpeedSetpoint posts its flag.

LEDOutput_Task — Yes. The ContextTable png shows 0 activations and 0.00% CPU. This is correct since no limits were crossed in this recording. Hence, VehicleMonitor never posted to ledOutputFlags and LEDOutput remained fully blocked. This confirms the "only post on state change" logic is working correctly.

Another recording was also done (LEDEvent.png) which shows how the LED task ran succesfully for ~220 microseconds to set the green LED when the speed crossed 75 mph.

## Include a screenshot of the events leading up to the scheduling of each task
1. ContextTable.png 
2. EventsListTimeline.png
3. LEDEvent.png