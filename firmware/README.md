# Firmware

- `closed-loop/main.c`: constant voltage and constant current with the INA226, OLED and encoder.
- `open-loop/main.c`: fixed duty set by the encoder. Used for the first tests.

The firmware on the board was built in STM32CubeIDE. The Makefile has only been checked for compiling. It needs `arm-none-eabi-gcc` and ST's [cmsis-device-f1](https://github.com/STMicroelectronics/cmsis-device-f1) and [cmsis-core](https://github.com/STMicroelectronics/cmsis-core):

```
make FW=closed-loop CMSIS_DEVICE=path/to/cmsis-device-f1 CMSIS_CORE=path/to/cmsis-core
```

`SHUNT_MOHM`, `V_GAIN_PERMILLE` and `I_GAIN_PERMILLE` at the top of `closed-loop/main.c` belong to this board and its INA226 module. Another build needs its own values.
