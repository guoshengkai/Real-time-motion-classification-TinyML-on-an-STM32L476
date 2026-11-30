# Real-time-motion-classification-TinyML-on-an-STM32L476
Real-time motion classification on STM32L476 using an ADXL356 accelerometer, with recorded data, reproducible training and embedded C inference.
Real-time motion classification on an STM32L476

Hardware: STM32L476 MCU (Nucleo-L476RG development kit board), EVAL-ADXL356CZ 3D accelerometer, ATK-BLE05 BLE module used for wireless data transmission.
L476_20260513_ADC is the real-time diagnosis MCU code, and "main_adxl356_capture.c" is the main.c code used in training data collection.

A NUCLEO-L476RG classifies a moving wooden board as **still**, **slow** or **fast** from an ADXL356 accelerometer. Its C classifier runs on the MCU, evaluates roughly two seconds of X-axis data and updates the label every half second. The sensor was mounted in a fixed orientation and movement was mainly along X.
The question was whether the board could recognise *pace* when a fast movement became weaker than usual. Answering it required both a record of what the sensor measured and a way to test the result on new physical movements.

![Offline training and on-device inference workflow](docs/workflow.png)

Stage | Input and operation | Output |
| --- | --- | --- |
| Capture on the NUCLEO-L476RG | Scan the EVAL-ADXL356CZ analog X, Y and Z outputs using ADC1 with circular DMA. Buffer 26 blocks of 64 frames at a measured 54.25 Hz per axis. | One labelled recording per reset. USART2 sends 1,664 rows of raw ADC counts to the PC over ST-LINK virtual COM. |
| Train and compare on the PC | Use round 01 to fit the original logistic regression and the two thresholds of the revised model. Use round 02 for repeatability and round 03 for the amplitude challenge. | Fitted parameters and recording-level splits for desktop window-by-window replay. |
| Classify on the NUCLEO-L476RG | Feed 108 consecutive X samples to the C classifier. Advance by 27 new samples per prediction. | A line containing `still`, `slow` or `fast` every 0.50 s after the initial window fills. USART2 feeds the PC and USART1 feeds the BLE module.


