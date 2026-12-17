/**
  * Newlib stubs, same role as the syscalls.c STM32CubeIDE generates.
  * printf is retargeted at the ST-LINK VCP (USART3).
  */
#include <errno.h>
#include <stdint.h>
#include <sys/stat.h>

#include "main.h"

extern UART_HandleTypeDef huart3;

int _write(int file, char *ptr, int len)
{
  (void)file;
  if (len <= 0) {
    return 0;
  }
  if (HAL_UART_Transmit(&huart3, (uint8_t *)ptr, (uint16_t)len, 100) != HAL_OK) {
    errno = EIO;
    return -1;
  }
  return len;
}

int _read(int file, char *ptr, int len)
{
  (void)file;
  (void)ptr;
  (void)len;
  errno = EINVAL;
  return -1;
}

int _close(int file)
{
  (void)file;
  return -1;
}

int _fstat(int file, struct stat *st)
{
  (void)file;
  st->st_mode = S_IFCHR;
  return 0;
}

int _isatty(int file)
{
  (void)file;
  return 1;
}

int _lseek(int file, int ptr, int dir)
{
  (void)file;
  (void)ptr;
  (void)dir;
  return 0;
}

int _getpid(void)
{
  return 1;
}

int _kill(int pid, int sig)
{
  (void)pid;
  (void)sig;
  errno = EINVAL;
  return -1;
}
