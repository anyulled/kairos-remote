#ifndef KAIROS_IMU_BMI270_H
#define KAIROS_IMU_BMI270_H

/**
 * I2C driver for the Bosch BMI270 6-axis IMU (0x68) on the M5Stack StopWatch C152.
 */
namespace ImuBmi270 {

bool begin();
bool readAccelG(float &ax, float &ay, float &az);
bool setEnabled(bool enabled);
bool isEnabled();
void enterLowPower();

} // namespace ImuBmi270

#endif // KAIROS_IMU_BMI270_H
