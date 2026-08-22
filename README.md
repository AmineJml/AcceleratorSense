# AccelSense - Motion Classification on STM32 with TinyML

A hands-on TinyML project. Deployed a neural network on an STM32 Nucleo-L476RG that classifies motion (idle, moving, shaking, tapping) from a live accelerometer feed at 100 Hz.

Built this to get past the theory and actually feel what deploying AI on embedded hardware is like. Wanted real experience with the full pipeline, from wiring up a sensor to running inference on the chip.

## Demo

https://github.com/user-attachments/assets/353f5865-2e53-49e0-aba0-8aaf891d828f

## Hardware

| Component | Role |
|-----------|------|
| STM32 Nucleo-L476RG | ARM Cortex-M4, 80 MHz, 128 KB RAM, 1 MB flash |
| MPU6050 (GY-521) | 3-axis accelerometer over I2C |

### Wiring
| MPU6050 | Nucleo |
|---------|--------|
| VCC | 3.3V |
| GND | GND |
| SDA | PB9 (D14, I2C1_SDA) |
| SCL | PB8 (D15, I2C1_SCL) |

![Setup](assets/photo.png)
*Development setup: Nucleo-L476RG with MPU6050 secured via tape (no breadboard needed for a 4-wire I2C connection)*

## Software

- STM32CubeIDE for building, flashing, debugging
- STM32CubeMX for peripheral config (I2C1, USART2)
- STM32 HAL, bare-metal, no RTOS
- Peripheral setup in C (HAL), converted to C++ (required by the Edge Impulse SDK)
- Edge Impulse for data collection, training, and model export
- CMSIS-PACK to integrate the model into the STM32 project

> Note: Claude was used as a coding assistant throughout the project.

## Model

- Input: 1000ms window of 3-axis accelerometer data at 100 Hz (300 samples)
- DSP: spectral features (63 features)
- Classifier: small dense NN (20 → 10 → 4), int8 quantized
- Classes: idle, moving, shaking, tapping
- Training accuracy: 99.5%
- Test accuracy: 91.26%
- Memory: 1.7 KB RAM, ~15.5 KB flash for the model
- Inference: 5 ms (4 ms DSP, 1 ms classifier)

[View the model, data, and training on Edge Impulse](https://studio.edgeimpulse.com/studio/1086094)

## Process

1. Wired up the MPU6050, got I2C talking, read WHO_AM_I to confirm the sensor was alive, then streamed raw accel over UART
2. Collected labeled motion samples across a few orientations using the Edge Impulse Data Forwarder
3. Trained the model in Edge Impulse Studio
4. Exported as a CMSIS-PACK, dropped it into the STM32 project
5. Wrote the inference loop: fill a 500ms window, run the classifier, print the class only when it changes

## What I Learned

- AI is unstable, needs a lot of data, and never actually hits 100%. If it does, something's wrong (usually the test set is too easy or the model is overfitting).
- The exact same setup has to be used for training and deployment. Sample rate, sensor orientation, window size, all of it. Mismatch and predictions becomes insanely wrong.
- On a chip with 128 KB of RAM, every design choice is a trade-off. Bigger window means better accuracy but no memory. Smaller window fits, but short events like taps get diluted.
- Even though the model can't fully replace hand-coded logic, it saved me from having to hand-tune filters and thresholds for every motion type. That's the real value of TinyML and it's easier to simply detect new motion, for example, waves, circular motions etc...

## Resources

- [Edge Impulse - Continuous Motion Recognition Tutorial](https://docs.edgeimpulse.com/tutorials/end-to-end/motion-recognition)
- [Edge Impulse - Run CubeMX CMSIS-PACK](https://docs.edgeimpulse.com/hardware/deployments/run-cubemx)
- [STM32 Nucleo-64 User Manual (UM1724)](https://www.st.com/resource/en/user_manual/um1724-stm32-nucleo64-boards-mb1136-stmicroelectronics.pdf)
- [STM32L4 HAL Driver Manual (UM1884)](https://www.st.com/resource/en/user_manual/um1884-stm32l4-series-cortexm4-mcus-stm32cube-hal-low-layer-drivers-user-manual-stmicroelectronics.pdf)
- [MPU6050 Register Map](https://invensense.tdk.com/wp-content/uploads/2015/02/MPU-6000-Register-Map1.pdf)


## Repo Structure

- `/AccSense` — main STM32 project running the model
- `/AccelSampling` — separate firmware used only to stream accel data for training

