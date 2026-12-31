/* FreeRTOS task entry points for the NUCLEO-F767ZI motor board.
 * CubeMX lists the same tasks in motor-767.ioc. */
#ifndef APP_FREERTOS_H
#define APP_FREERTOS_H

void app_freertos_init(void);
void StartMotionTask(void *argument);
void StartCameraTriggerTask(void *argument);
void StartTensionTask(void *argument);
void StartConsoleTask(void *argument);
void StartDefaultTask(void *argument);

#endif /* APP_FREERTOS_H */
