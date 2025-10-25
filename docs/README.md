# 参赛技术文档（STM32F103 全向底盘 + 云台）

- MCU：STM32F103C8T6（72MHz）
- 执行：麦克纳姆底盘直流电机×4，云台舵机×2（SG90/MG995）
- 输入：PS2 手柄（软件 SPI）
- 主要外设：TIM1（电机 PWM）、TIM2（舵机 PWM）、GPIO、软件 SPI
- 关键源码：`Core/Src/main.c`, `Core/Src/tim.c`, `Core/Src/gpio.c`, `motor/motor.c`, `PS2/Crtl/PS2.c`
- 机械结构（小车1）：参考滚筒式捡球器，将小球通过滚筒收集
- 小车（2）：使用机械臂结构，将小球捡入小车1的收集框
---
## 电控：

## 一、项目目标与背景

实现基于 PS2 手柄的人机交互：
- 右摇杆控制底盘平移与原地旋转
- 左摇杆控制云台俯仰/水平
- 保证电机响应平滑、舵机定位稳定、控制直观可靠

核心难点：
- 舵机与电机对 PWM 频率的需求不同（50Hz vs 10kHz）
- 摇杆连续控制与按键离散控制的优先级冲突
- 软件 SPI 的时序鲁棒性与数据映射的正确性

---

## 二、系统架构

- 输入层：PS2 手柄 → 软件 SPI 解析，输出 XY ∈ [-500, 500] 与按键矩阵
- 控制层：
  - 麦克纳姆解算：x/y 平移与角速度 Vw 合成四轮速度
  - 舵机映射：[-500,500] → [500, 2500] μs 脉宽
  - 优先级：按键 > 摇杆（避免相互覆盖导致抖动）
- 执行层：
  - 电机：TIM1_CH1..4 PWM + GPIOB(8..15) 方向
  - 舵机：TIM2_CH1..2（PA0、PA1）50Hz PWM

---

## 三、硬件与引脚映射

- 舵机（云台）：
  - 信号：PA0 (TIM2_CH1)、PA1 (TIM2_CH2)
  - 电源：5V 稳定供电（≥1A，建议与电机分路供电），共地（GND 必须与 MCU 共地）
- 电机：
  - PWM：PA8..PA11（TIM1_CH1..4）
  - 方向：GPIOB 8..15（推挽输出）
- PS2（软件 SPI，示例）：
  - CS/CLK/MOSI/MISO → PA4/PA5/PA7/PA6（`gpio.c` 已配置）

### 3.1 引脚-外设对照表

| 功能 | 引脚 | 外设/通道 | 模式 |
|---|---|---|---|
| 舵机1（水平） | PA0 | TIM2_CH1 | AF_PP |
| 舵机2（俯仰） | PA1 | TIM2_CH2 | AF_PP |
| 电机1 PWM | PA8 | TIM1_CH1 | AF_PP |
| 电机2 PWM | PA9 | TIM1_CH2 | AF_PP |
| 电机3 PWM | PA10 | TIM1_CH3 | AF_PP |
| 电机4 PWM | PA11 | TIM1_CH4 | AF_PP |
| 电机方向 | PB8..PB15 | GPIO | 推挽输出 |
| PS2 时序 | PA4/5/6/7 | GPIO | 见 `gpio.c` |

### 3.2 连接示意（Mermaid）

```mermaid
flowchart LR
  subgraph STM32F103
    PA0[TIM2_CH1]
    PA1[TIM2_CH2]
    PA8[TIM1_CH1]
    PA9[TIM1_CH2]
    PA10[TIM1_CH3]
    PA11[TIM1_CH4]
    PB8[DIR1]
    PB9[DIR1']
    PB10[DIR2]
    PB11[DIR2']
    PB12[DIR3]
    PB13[DIR3']
    PB14[DIR4]
    PB15[DIR4']
  end

  PA0 -->|PWM 50Hz| Servo1[云台舵机1]
  PA1 -->|PWM 50Hz| Servo2[云台舵机2]

  PA8 -->|PWM 10kHz| Driver1
  PA9 -->|PWM 10kHz| Driver2
  PA10 -->|PWM 10kHz| Driver3
  PA11 -->|PWM 10kHz| Driver4

  PB8 --> Driver1
  PB9 --> Driver1
  PB10 --> Driver2
  PB11 --> Driver2
  PB12 --> Driver3
  PB13 --> Driver3
  PB14 --> Driver4
  PB15 --> Driver4

  subgraph Power
    V5[5V 舵机电源]
    VM[电机电源]
    GND[共地]
  end

  V5 -.-> Servo1
  V5 -.-> Servo2
  VM -.-> Driver1 & Driver2 & Driver3 & Driver4
  GND --- STM32F103
  GND --- Servo1
  GND --- Servo2
  GND --- Driver1 & Driver2 & Driver3 & Driver4
```

> 说明：舵机与电机建议分路供电，但 MCU 与所有执行机构必须共地。

### 3.3 L298N 双路电机驱动模块接线（2 块板驱动 4 个电机）

项目使用 4 个直流电机，建议使用 2 块 L298N 模块（每块 2 路）。将 TIM1 的 4 路 PWM 分别接到两块板的 ENA/ENB，引脚对应关系如下：

| 电机 | PWM 引脚 | 连接到 L298N | 方向引脚（MCU → L298N） |
|---|---|---|---|
| Motor1 | PA8 (TIM1_CH1) | 模块A ENA | PB8 → IN1，PB9 → IN2 |
| Motor2 | PA9 (TIM1_CH2) | 模块A ENB | PB10 → IN3，PB11 → IN4 |
| Motor3 | PA10 (TIM1_CH3) | 模块B ENA | PB12 → IN1，PB13 → IN2 |
| Motor4 | PA11 (TIM1_CH4) | 模块B ENB | PB14 → IN3，PB15 → IN4 |

接线要点：
- 请移除 L298N 模块上 ENA/ENB 的短路帽（若存在），否则 EN 引脚被固定为高电平，PWM 将无效。
- L298N 逻辑电源 5V、驱动电源 VM（7–35V）与 MCU 必须共地；PWM 为“高电平使能”。
- 方向真值表（与代码 motor_X_forward/backward 保持一致）：
  - 前进：INx=1, INx'=0；后退：INx=0, INx'=1
  - 刹车（快速）：INx=1, INx'=1；自由滑行：INx=0, INx'=0（本项目默认不使用，按需扩展）
- L298N 输出为达林顿结构，存在 ~2V 压降；请适当提高电机供电电压并注意散热（建议加散热片）。
- L298N 典型连续电流 1–1.5A/相，峰值 2A；大电流电机不建议使用 L298N。
- STM32F103 的 3.3V 逻辑一般可被 L298N 识别为高电平（Vih≈2.3V@5V），若边界不稳，建议在 ENA/ENB 线上加上拉或使用电平转换。

L298N 双模块拓扑（示意）：

```mermaid
flowchart TB
  subgraph MCU[STM32F103]
    PA8[PA8 TIM1_CH1]
    PA9[PA9 TIM1_CH2]
    PA10[PA10 TIM1_CH3]
    PA11[PA11 TIM1_CH4]
    PB8[PB8 IN1]
    PB9[PB9 IN2]
    PB10[PB10 IN3]
    PB11[PB11 IN4]
    PB12[PB12 IN1]
    PB13[PB13 IN2]
    PB14[PB14 IN3]
    PB15[PB15 IN4]
  end

  subgraph L298N_A[L298N 模块A]
    ENA_A[ENA]
    ENB_A[ENB]
    IN1_A[IN1]
    IN2_A[IN2]
    IN3_A[IN3]
    IN4_A[IN4]
    M1A((Motor1))
    M2A((Motor2))
  end

  subgraph L298N_B[L298N 模块B]
    ENA_B[ENA]
    ENB_B[ENB]
    IN1_B[IN1]
    IN2_B[IN2]
    IN3_B[IN3]
    IN4_B[IN4]
    M3B((Motor3))
    M4B((Motor4))
  end

  PA8 --> ENA_A
  PA9 --> ENB_A
  PA10 --> ENA_B
  PA11 --> ENB_B

  PB8 --> IN1_A
  PB9 --> IN2_A
  PB10 --> IN3_A
  PB11 --> IN4_A

  PB12 --> IN1_B
  PB13 --> IN2_B
  PB14 --> IN3_B
  PB15 --> IN4_B

  IN1_A -.-> M1A
  IN2_A -.-> M1A
  ENA_A -.-> M1A
  IN3_A -.-> M2A
  IN4_A -.-> M2A
  ENB_A -.-> M2A

  IN1_B -.-> M3B
  IN2_B -.-> M3B
  ENA_B -.-> M3B
  IN3_B -.-> M4B
  IN4_B -.-> M4B
  ENB_B -.-> M4B

  subgraph Power[供电]
    VM[电机电源 VM]
    V5[逻辑 5V]
    GND[共地]
  end

  VM -.-> L298N_A & L298N_B
  V5 -.-> L298N_A & L298N_B
  GND --- MCU & L298N_A & L298N_B
```

---

## 四、固件配置与“为什么”

### 4.1 TIM2（舵机 50Hz，高精度）
- 目的：标准舵机 20ms 周期，0.5–2.5ms 脉宽控制角度
- 配置（见 `tim.c`）：
  - Prescaler = 71 → 72MHz/(71+1) = 1MHz → 1tick=1µs
  - Period = 19999 → (19999+1)×1µs = 20ms（50Hz）
  - PWM 模式 1，极性高，AF_PP 引脚
- 代码要点（见 `main.c`, `motor.c`）：
  - 启动：`HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1/2);`
  - 上电居中：`__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_x, 1500);`
  - 运行更新：限制到 [500, 2500]
- 选择理由：1µs 分辨率确保定位平滑、减小抖动

### 4.2 TIM1（电机 10kHz，静音与效率）
- 目的：电机 PWM 采用 8–20kHz，降低可闻噪声、响应更线性
- CubeMX 建议：
  - Prescaler = 71，Period = 99 → 1MHz/(99+1) = 10kHz
  - Preload Enable（ARR/CCR 预装载启用）
  - Pulse 初值 = 0
- 代码适配（见 `motor.c`）：
  - PWM 写入范围调整为 [0..99]
  - 方向 GPIO 推挽高速，翻转敏捷
- 设计取舍：10kHz 兼顾静音与控制分辨率（1%）

### 4.3 GPIO/时钟与常见坑
- TIM ClockSource 必须选 Internal，未开将无 PWM 输出
- PWM 引脚配置应在 `HAL_TIM_MspPostInit()` 中设 AF_PP，避免被 `gpio.c` 误覆盖
- 时钟树：HSE→PLL×9=72MHz，APB2 为 TIM1，APB1 为 TIM2

---

## 五、控制算法与数据映射

### 5.1 PS2 摇杆与舵机
- 摇杆 XY ∈ [-500, 500]
- 映射：`angle = 1500 + (XY/500)*1000`，再限幅到 `[500, 2500]`
- 写入：`__HAL_TIM_SET_COMPARE(&htim2, CH, angle)`
- 可加“死区”与低通滤波（例如 |XY|<20 视为 0）

### 5.2 麦克纳姆轮解算（`motor.c::dipan_sport`）
- 速度合成（基于右摇杆与 L1/R1 旋转指令）：
  - v1 = x + y + Vw
  - v2 = x − y − Vw
  - v3 = −x + y + Vw
  - v4 = −x − y − Vw
- 方向：符号决定方向；幅值取绝对值
- 限幅：匹配 TIM1 ARR=99 → |vi|∈[0..99]
- 写入：`motor_speed(v1, v2, v3, v4)` 同步更新四路 PWM

---

## 六、调试与问题闭环

1) 舵机抖动/可手掰动：
- 检查 TIM2 ClockSource 是否 Internal、PWM 是否启动
- 上电即写 1500 居中
- 电源独立且共地；波形应为 50Hz，1.5ms 居中
- 按键与摇杆互斥：先停用按键函数验证稳定，再引入优先级
- 对摇杆加入死区/滤波，角度限幅防端点抖动

2) 电机不给力/啸叫：
- 避免电机使用 50Hz 配置；TIM1 设为 10kHz
- 代码内将 PWM 范围改为 [0..99]

3) PS2 数据错位/符号错误：
- XY 使用 `int16_t`；确认 X/Y 轴方向并统一映射为 [-500, 500]

4) 引脚模式被覆盖：
- 仅在 `HAL_TIM_MspPostInit()` 设置 AF_PP；避免 `gpio.c` 二次覆盖 PWM 引脚

---

## 七、构建与运行

1. 打开 CubeMX（`tt_dipan_103.ioc`）确认：
   - TIM2：PSC=71，ARR=19999，PWM1，Pulse=1500，ClockSource=Internal
   - TIM1：PSC=71，ARR=99，PWM1，Pulse=0，Preload Enable，ClockSource=Internal
   - 引脚：PA0/PA1 舵机；PA8..PA11 电机；PB8..PB15 方向
2. 生成代码并用 Keil/MDK 打开 `MDK-ARM/tt_dipan_103.uvprojx`
3. 编译与下载到板子
4. 上电自检：
   - 示波器查看 PA0/PA1：50Hz、1.5ms 居中
   - 右摇杆：平移/旋转；左摇杆：云台动作

---

## 八、性能与测试

- 舵机定位分辨率：1µs（50Hz）
- 电机控制分辨率：1%（10kHz）
- 听感：10kHz 显著降低噪声
- 循环：默认 10ms，可根据需要降至 2–5ms 提升响应

测试建议：
- 单元：示波器验证两组 PWM 频率/脉宽
- 集成：摇杆边界/正交测试、按键优先策略、急停与反向切换

---

## 九、质量门禁（本次评估）

- Build：PASS（当前源码在 Keil/MDK 可正常编译）
- Lint/Typecheck：N/A（C 工程未引入静态检查；建议后续加入 MISRA/clang-tidy）
- Tests：手动与示波器验证 PASS（建议完善硬件在环自动化）

> 若评测环境差异导致构建问题，请依据本章参数复核 TIM/GPIO 配置。

---

## 十、未来优化

- 舵机角度滤波（移动平均/一阶低通/卡尔曼）与速度斜坡
- 电机闭环（编码器 + PID）与动力学约束
- 参数外置化（JSON/宏表），快速标定/校准
- 引入单元测试与硬件在环测试

---

## 附录 A：公式与速查

- 舵机：
  - 0°≈500µs，90°≈1500µs，180°≈2500µs（TIM2：1tick=1µs）
- 麦轮：
  - v1 = x + y + Vw
  - v2 = x − y − Vw
  - v3 = −x + y + Vw
  - v4 = −x − y − Vw
- 电机 PWM（10kHz）：CCR ∈ [0..99]，占空比≈CCR/100

---

## 附录 B：常见故障速排

- 无 PWM：检查 TIM ClockSource、AF_PP、`HAL_TIM_PWM_Start`
- 舵机软：检查 5V、GND 共地、50Hz/1.5ms
- 电机弱：确认 TIM1=10kHz、CCR 不再限定 2000/20000
- 抖动：限幅 + 死区 + 滤波；避免按钮与摇杆同时改写

---

## 机械架构

本章仅从“机械”视角描述两台小车的总体方案、机构尺寸建议、装配定位与维护要点，避免与电控重复。

### 1. 总体方案与分工

- 小车1（收集车）：前置“滚筒式捡球器”，将地面小球卷入上方收集框内；适合持续进料与缓存。
- 小车2（输送车）：前置“两关节机械臂 + 夹爪”，将地面小球拾取并送入小车1的收集框；强调灵活操作与对位精度。

两车在比赛场地内协同：小车2完成拾取与投放，小车1负责高吞吐与存储。

### 2. 底盘与几何布局（通用）

- 轮距 Lx：200–260 mm；轴距 Ly：200–260 mm（可按轮径与场地约束微调）。
- 麦克纳姆轮采用“X 型”安装：
  - 左前滚子指向右下（↘），右前↙，左后↗，右后↖；保git add .
git commit -m "init: STM32 全向底盘项目与技术文档"证侧移时滚子合力方向与车体轴严格正交。
- 重心控制：电池与收集框尽量靠近几何中心；高位机构（云台/机械臂）尽量轻量化；大加速/急停不产生翘头或侧倾。
- 结构刚度：选用铝型材或碳板+立柱方案，设置加强筋，减少侧移与撞击时的扭摆。

顶视示意（仅机构方块）：

```mermaid
flowchart LR
  subgraph Chassis[底盘顶视]
    LF[左前轮]
    RF[右前轮]
    LB[左后轮]
    RB[右后轮]
    Center[几何中心/电池/控制仓]
  end
  LF --- Center --- RF
  LB --- Center --- RB
  style Center fill:#f6f9ff,stroke:#7aa2ff
```

### 3. 小车1：滚筒式捡球器（收集车）

目标：以滚筒的“压送 + 抓取”作用，将球体沿导流面卷入收集框，追求持续进料与抗抖落。

- 结构要点：
  - 单/双滚筒均可，推荐双滚筒同向转动，上滚筒配合上导流板，形成“上抬入料”通道。
  - 滚筒前缘离地 5–15 mm，既能接触球面又不刮地；入料角 15–30°。
  - 导流板采用塑料/碳板，近滚筒端贴覆耐磨低摩擦材料（如 UHMW-PE 胶带）。
  - 收集框入口略宽于滚筒宽 3–5 mm，两侧加软质边条防弹出；框体底部覆海绵/硅胶以降噪及减震。
- 尺寸建议（以直径 40–60 mm 球体为例）：
  - 滚筒直径：40–60 mm；滚筒中心间距：直径的 0.9–1.1 倍（双滚筒方案）。
  - 滚筒有效宽度 ≥ 收集框内宽（预留 2–3 mm 边隙）。
- 传动与安装：
  - 使用同步带或直连联轴器；两侧设可调偏心轴承座，便于张力与平行度微调。
  - 支架与底盘采用“T型槽+直角码”定位；首装以“滚筒轴线平行底盘 X 轴”为准，误差 ≤0.5°。
- 防护与维护：
  - 滚筒端部加端盖与防缠绕锥罩；定期清理胶皮粘附的碎屑与粉尘。

侧视示意（滚筒与导流）：

```mermaid
flowchart TB
  Ground[地面]
  Roller1((滚筒))
  Guide[/导流板/]
  Bin[收集框]
  Ground --> Roller1 --> Guide --> Bin
```

### 4. 小车2：机械臂输送车（两关节 + 夹爪）

目标：在有限空间内实现对地面球的拾取、抬升与对位投放，强调行程覆盖与重复精度。

- 机构形式：
  - 基座关节（J1）：水平旋转（±90° 推荐），实现左右取球与对位。
  - 臂部关节（J2）：俯仰（0–120° 推荐），实现落地/抬升；末端夹爪负责夹持。
  - 夹爪：并联式或齿轮联动式，两指内贴软胶（硅胶/泡棉）提高摩擦并保护球面。
- 连杆与行程：
  - 上臂/前臂长度按“地面到收集框上沿”的几何高度设计；展开时末端能越过小车1框沿 20–40 mm。
  - 关节限位采用机械挡块 + 行程孔位；避免舵机/减速箱硬顶。
- 安装与配重：
  - 基座尽量靠近底盘几何中心；必要时在车尾加可拆配重块，抬臂时保持前后轮接地。
  - 各关节轴承座使用金属立柱与加强板，减少抖动与挠度。
- 调整与标定：
  - 初装以“J1=0° 指向车头，J2=中位”作为零位，装臂后进行机械零位微调。
  - 夹爪开合间隙略小于球径 10–20%，确保夹持时有弹性压缩量。

末端作业示意：

```mermaid
flowchart LR
  Base[基座 J1]
  Arm1[上臂]
  Arm2[前臂 J2]
  Gripper[夹爪]
  GroundBall((地面球))
  Base --> Arm1 --> Arm2 --> Gripper
  Gripper -.抓取.-> GroundBall
```

### 5. 装配与对位校准（建议流程）

1) 底盘方正：将四轮放置在平整平台，测量对角线差 <2 mm；滚子相对角度对称。
2) 滚筒平行：测量滚筒两端到底盘参考边的距离差 <1 mm；以样板块校正导流板角度。
3) 机械臂零位：在几何中位安装舵臂与连杆；检查满行程无干涉，端位留 3–5° 安全余量。
4) 投放对位：以标靶板模拟小车1框沿，调整臂长与末端高度，保证“越沿后 20–40 mm”的安全落差。

### 6. 材料与工艺建议

- 主承力件：铝型材/碳板（≥3 mm），重要连接位加角码 + 弹垫 + 螺纹胶。
- 滚筒外覆：丁晴橡胶/硅胶套；轴承 625/626 级别，带防尘盖。
- 导流板：PC/亚克力 2–3 mm，边缘倒角；贴低摩擦膜材以防刮球。
- 连杆与夹爪：铝合金/CFRP 板切割；关键孔位铣后复孔，保证同轴度。

### 7. 维护与安全

- 每场前检查紧固件、滚筒包胶、夹爪软胶与轴承间隙；发现裂纹/松动及时更换。
- 滚筒通道保持清洁，避免杂物缠绕；机构运动范围外设置防护罩避免误触。
- 运输时对机械臂进行折叠锁止，滚筒入口加挡板或绑带固定。


