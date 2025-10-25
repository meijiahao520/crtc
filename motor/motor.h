// 电机与云台控制头文件
#include "main.h"
#include "tim.h"
#include "gpio.h"
#include "PS2.h"

// PS2 摇杆数据（-500到500）
extern int16_t XY[4];

// 舵机角度全局变量
extern float angle1_global;
extern float angle2_global;
void motor_1_forward(void);
void motor_1_backward(void);

void motor_2_forward(void);
void motor_2_backward(void);

void motor_3_forward(void);
void motor_3_backward(void);

void motor_4_forward(void);
void motor_4_backward(void);

// 设置四个电机的 PWM（0-2000）
void motor_speed(int16_t motor1,int16_t motor2,int16_t motor3,int16_t motor4);
    
// 底盘控制（麦克纳姆轮合成）
void dipan_sport(void);
// 云台两路舵机控制
void yuntai_sport(void);

void servo_one(void);
void servo_two(void);
void transform_PSdata_circle(void);