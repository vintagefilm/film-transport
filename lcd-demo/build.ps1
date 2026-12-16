# Builds lcd-demo.elf/.bin with the GCC toolchain bundled in STM32CubeIDE 1.18 and the STM32CubeU5 HAL.
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$gccBin = (Get-ChildItem "C:\ST\STM32CubeIDE_1.18.0\STM32CubeIDE\plugins\com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3*\tools\bin")[0].FullName
$fw = "$env:USERPROFILE\STM32Cube\Repository\STM32Cube_FW_U5_V1.7.0"
$hal = "$fw\Drivers\STM32U5xx_HAL_Driver"
$out = "$root\build"
New-Item -ItemType Directory -Force $out | Out-Null

$gcc = "$gccBin\arm-none-eabi-gcc.exe"
$cpu = @('-mcpu=cortex-m33', '-mthumb', '-mfpu=fpv5-sp-d16', '-mfloat-abi=hard')
$cflags = $cpu + @('-std=gnu11', '-O2', '-g3', '-Wall', '-ffunction-sections', '-fdata-sections',
  '-DUSE_HAL_DRIVER', '-DSTM32U575xx',
  "-I$root\Inc", "-I$hal\Inc", "-I$fw\Drivers\CMSIS\Device\ST\STM32U5xx\Include", "-I$fw\Drivers\CMSIS\Include")

$halSrc = 'stm32u5xx_hal', 'stm32u5xx_hal_cortex', 'stm32u5xx_hal_rcc', 'stm32u5xx_hal_rcc_ex',
  'stm32u5xx_hal_gpio', 'stm32u5xx_hal_pwr', 'stm32u5xx_hal_pwr_ex', 'stm32u5xx_hal_icache',
  'stm32u5xx_hal_flash', 'stm32u5xx_hal_flash_ex', 'stm32u5xx_hal_dma', 'stm32u5xx_hal_dma_ex', 'stm32u5xx_hal_exti', 'stm32u5xx_hal_sram', 'stm32u5xx_ll_fmc' |
  ForEach-Object { "$hal\Src\$_.c" }
$sources = @(Get-ChildItem "$root\Src\*.c" | ForEach-Object FullName) + $halSrc

$objs = @()
foreach ($s in $sources) {
  $o = "$out\$([IO.Path]::GetFileNameWithoutExtension($s)).o"
  & $gcc @cflags -c $s -o $o; if ($LASTEXITCODE) { throw "compile failed: $s" }
  $objs += $o
}
$so = "$out\startup.o"
& $gcc @cpu -x assembler-with-cpp -c "$root\startup_stm32u575zitxq.s" -o $so; if ($LASTEXITCODE) { throw 'asm failed' }
$objs += $so

$ldflags = @("-T$root\STM32U575ZITXQ_FLASH.ld", '--specs=nano.specs', '--specs=nosys.specs', '-Wl,--gc-sections', "-Wl,-Map=$out\lcd-demo.map")
& $gcc @cpu @ldflags @objs -o "$out\lcd-demo.elf"
if ($LASTEXITCODE) { throw 'link failed' }
& "$gccBin\arm-none-eabi-objcopy.exe" -O binary "$out\lcd-demo.elf" "$out\lcd-demo.bin"
& "$gccBin\arm-none-eabi-size.exe" "$out\lcd-demo.elf"
