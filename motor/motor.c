#include "motor.h"
#include "PS2.h"
#include <math.h>

int speed1 = 800;
int speed2 = 800;
int speed3 = 800;
int speed4 = 800;
int a = 1;
// 全局变量，用于监测舵机角度
float angle1_global = 1500;
float angle2_global = 1500;


void motor_1_forward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_SET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_RESET);
}

void motor_1_backward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_8, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_9, GPIO_PIN_SET);
}
void motor_2_forward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_SET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_RESET);
}
void motor_2_backward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_10, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_11, GPIO_PIN_SET);
}
void motor_3_forward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_SET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_RESET);
}
void motor_3_backward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_12, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_13, GPIO_PIN_SET);
}
void motor_4_forward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_SET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);
}

void motor_4_backward()
{
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_14, GPIO_PIN_RESET);
	HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_SET);
}

//motor1 - 0-2000
void motor_speed(int16_t motor1,int16_t motor2,int16_t motor3,int16_t motor4)
{
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1,motor1);
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2,motor2);
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_3,motor3);
	__HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_4,motor4);

}

void dipan_sport()
{
	// 将摇杆范围[-500,500]线性映射到电机PWM范围[-99, 99]
	float x = (float)XY[3] / 500 * 99;  // 前进分量（右摇杆X，正值前进）
	float y = (float)XY[2] / 500 * 99;  // 左右分量（右摇杆Y，正值右移）
	
	// 旋转分量：L1 逆时针，R1 顺时针（固定速度，可调）
	float Vw = 0;
	if (All_But[PSB_L1] == 1) Vw = -30;  // 逆时针（负值），调整旋转速度
	if (All_But[PSB_R1] == 1) Vw = 30;   // 顺时针（正值），调整旋转速度
	
	// 麦轮解算公式（叠加平移 + 旋转）
	float v_1 = x + y + Vw;
	float v_2 = x - y - Vw;
	float v_3 = -x + y + Vw;
	float v_4 = -x - y - Vw;
	
	// 取绝对值并设置方向（正值前进，负值后退）
	if (v_1 > 0) motor_1_forward();
	else motor_1_backward();
	if (v_2 > 0) motor_2_forward();
	else motor_2_backward();
	if (v_3 > 0) motor_3_forward();
	else motor_3_backward();
	if (v_4 > 0) motor_4_forward();
	else motor_4_backward();
	
	// 限制 PWM 范围 [0, 99] 并输出
	v_1 = fabs(v_1) > 99 ? 99 : fabs(v_1);
	v_2 = fabs(v_2) > 99 ? 99 : fabs(v_2);
	v_3 = fabs(v_3) > 99 ? 99 : fabs(v_3);
	v_4 = fabs(v_4) > 99 ? 99 : fabs(v_4);
	
	motor_speed((int16_t)v_1, (int16_t)v_2, (int16_t)v_3, (int16_t)v_4);
    
// 速度示例（保留思路作为参考，不参与运行）
// speed1 = speed3 = 0.4 * sqrt((XY[3]-500)^2 + (XY[2]-500)^2) + 800;
// if (XY[3] < 500) { motor_1_forward(); }
// if (XY[3] > 500) { motor_1_backward(); }

};

void yuntai_sport()
{
	// 将摇杆值范围[-500,500]映射到舵机PWM脉宽微调范围约[±1000]
	float y = (float)XY[1] / 500 * 1000; // 左摇杆Y，正值向上
	float x = (float)XY[0] / 500 * 1000; // 左摇杆X，正值向右
	
	// 初始角度（根据实际机械安装与结构设定）
	float angle1_c = 1500; 
	float angle2_c = 1500; // 500-2500 对应约 0-180 度（具体与舵机、频率、定时器周期相关）
	
	// 灵敏度系数
	float a = 1;
	float b = 1;
	
	// 根据摇杆偏移调节占空比，从而改变舵机角度；x为正向右，y为正向上（根据实际安装调整）
	angle1_global = angle1_c + x * a;
	angle2_global = angle2_c + y * b;
	
	// 限制角度范围（假设 500-2500 对应 0-180°）
	if (angle1_global < 500) angle1_global = 500;
	if (angle1_global > 2500) angle1_global = 2500;
	if (angle2_global < 500) angle2_global = 500;
	if (angle2_global > 2500) angle2_global = 2500;
	
	__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,angle1_global);
	__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_2,angle2_global);
	
	
// if (angle1 >= 50) { __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,angle1); }
// else { angle1 = 250; __HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,angle1); }
						
};

void servo_one()
{
	
	int  L1_pressed= All_But[PSB_Up];
	int R1_pressed = All_But[PSB_Down];  // 读取按键状态示例
	if( L1_pressed ==0) 
	{
		__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,500);
		HAL_Delay(10);
		
	} // 读取另一个按键
	if(R1_pressed==0)
	{
		__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_1,2500);
			HAL_Delay(10);
	}
	
};

void servo_two()
{
	int L2_pressed = All_But[PSB_Triangle];
	int R2_pressed = All_But[PSB_Cross];  // 读取按键状态示例
	if( L2_pressed ==1) 
	{
		__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_2,500);
	} // 另一个按键
	
	if(R2_pressed==1)
	{
		__HAL_TIM_SET_COMPARE(&htim2,TIM_CHANNEL_2,2500);
	}
};
//此实现支持连续和离散控制，即可摇杆控制又可按键控制，但按键优先级高于摇杆

void transform_PSdata_circle()
{
	// 读取 L1 和 R1 按键按下状态
	int L1_pressed = All_But[PSB_L1];  // L1 按键
	int R1_pressed = All_But[PSB_R1];  // R1 按键
    
	int Vw = 300;  // 旋转速度（角速度等效）
    int W1, W2, W3, W4;

	// 若按下 L1，逆时针旋转（四个轮子速度与方向按麦克纳姆轮模型设置）
    if (L1_pressed == 0)
    {
        W1 = -Vw;
        W2 = Vw;
        W3 = Vw;
        W4 = -Vw;
    }
	// 若按下 R1，顺时针旋转
    else if (R1_pressed == 0)
    {
        W1 = Vw;
        W2 = -Vw;
        W3 = -Vw;
        W4 = Vw;
    }
    // ���õ�� PWM ֵ
	// 输出到电机PWM
    motor_speed(W1, W2, W3, W4);
}



