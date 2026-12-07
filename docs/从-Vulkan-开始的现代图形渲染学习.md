---
title: 从 Vulkan 开始的现代图形渲染学习
date: 2026-10-18 17:36:47
tags: Graphics
toc: true
summary: "从 Vulkan 开始的现代图形渲染学习"
---

*[配套工程实践：vwzrender](https://github.com/Zwei-Reverberate/vwzrender)*

# 1. 图形渲染概述

## 1. 成像原理

我们看到物体,是因为光源(太阳、灯泡)发出的光照射到物体上,物体与光发生交互后,一部分光朝向我们的眼睛传播,眼睛把它转换成了视觉信号。

光沿直线传播，可以被物体改变方向和形态。物体与光的交互方式决定了我们所看到的物体的外观：

- 自发光：物体自身发光；
- 吸收：光被物体吸收掉；
- 反射：光在物体表面弹开，粗糙表面产生漫反射，光滑表面产生镜面反射。

&nbsp;

图形渲染所研究的问题是：给定一个虚拟三维场景(几何、材质、光源)和一台虚拟相机,计算出成像平面上每个点的颜色。其中：

- 场景中每个点的颜色，并非其本身的颜色。而是沿着光路最终到达相机的所有光的叠加，涉及光照、阴影、多次反射等全局现象
- 成像平面上的每个点在计算机里是离散的像素，这要求连续的光学过程必须被离散化。而离散化又会引入误差，需要采样理论和抗锯齿来解决

&nbsp;

## 2. 图像

把成像平面上的每个位置 $(x, y)$ 对应的光和颜色记为 $I(x, y)$。一个理想(连续、无限精细)的图像就是这样一个二维函数。渲染的本质,就是计算这个函数在各个位置上的值。

现代显示器由数百万个可独立控制亮度的发光单元组成。每个单元就是一个像素（像素包含红、绿、蓝三个子像素）。

>光线是不同波长电磁波的混合。人眼中有三种锥细胞，对红、绿、蓝三段的敏感度不同，任何光谱分布落到人眼中都可以压缩成三个数。
>
>因此显示器只需要用红、绿、蓝三个子像素就可以让视觉合成出相应的色感，而不需要还原真实完整的光谱。渲染器中的颜色通常是三个分量，代表红、绿、蓝三种基色光的亮度贡献：
>$$
>color = (R, G, B) \quad \quad R,G,B \in [0, 1](\text{或} [0, 255])
>$$

显示器无法直接处理上文提及的连续二维函数，它只有有限个像素，每个像素只能被赋予一组红、绿、蓝的亮度值。因此，渲染必须先把 $I(x, y)$ 离散化：将成像平面划分成 $W × H$ 的网格， 每个格子对应一个像素。对第 $(i, j)$ 个像素，通常取它的中心 $(x_i, y_i)$，计算 $C_{ij} = I(x_i, y_i)$，更准确的做法是对该像素覆盖的小区域做平均或积分 $C_{ij} = \frac{1}{|P_{i, j}|} \int_{P_{ij}}I(x, y)dxdy$。这样连续的二维函数 $I(x,y)$ 就变成了一个有限的离散像素数组 $\{ C_{ij} \}^{W, H}_{i = 1, j = 1}$。

&nbsp;

## 3. 光栅化与光线追踪

现在回到核心问题：对屏幕上的每一个像素，怎样知道达到它的光是什么颜色？

模拟所有光子是物理正确但不可用的，因为计算量过于庞大。所有的实时渲染算法都是本质上都是对光的传输过程做近似。这些方法可以归纳为光线追踪和光栅化两大流派。

&nbsp;

### 1. 光线追踪

光路是可逆的。与其追踪概率极低的从光源出发，最终恰好落进眼睛的光，不如反向追踪：

- 从相机出发，朝每个像素方向投射一条射线，找出它与场景的第一个交点，计算交点处的光照；
- 如果光线在交点处发生镜面反射或折射，就继续递归追踪下去；
- 如果是漫反射则按照材质的 BRDF 进行重要性采样，用蒙特卡洛积分估计间接光照，并可通过俄罗斯轮盘赌等策略适时终止路径。

>虽然表述上是朝着画布的像素方向投射射线，但画布本身并无物理实体，不参与任何遮挡关系。像素先于射线存在。

&nbsp;

光线追踪与物理过程一一对应。反射，折射，阴影等全局效果天然正确，不用为每种效果使用特例算法。

但每条射线都要在场景中做求交，代价与像素数量和递归深度成正比。传统光线追踪慢到只能离线渲染，虽然现代 GPU 带上了专用的光追单元，但实时渲染中光追依然只是混合渲染的一部分。

>当今渲染的主流实践是混合渲染，为保证实时性，光栅化负责主体几何与着色，光追单元负责反射、阴影、全局光照等部分。

&nbsp;

### 2. 光栅化

光线追踪以像素为中心。从画布上的像素出发，向场景发射射线，求出交点。

光栅化以物体为中心。将场景的物体投影到画布上，求出覆盖了哪些像素。

&nbsp;

光栅化对每个三角形判定覆盖了哪些像素这一步非常适合硬件并行。但遮挡关系这类全局信息在局部判定中天然缺失，需要额外手段如深度缓冲，阴影贴图等模拟全局效果。

&nbsp;

## 4. 渲染管线

光栅化“把三角形投影到像素网格”这一思路可拆解成一条流水线。

流水线思想与现代工厂一致：把复杂过程划分成若干阶段，每个阶段只做一件小而确定的事，阶段间用数据流连接，再配合并行执行，大幅提高效率。

从逻辑上可划分为应用程序 → 几何 → 光栅化 → 像素处理 四个阶段。

&nbsp;

### 1. 应用程序阶段

这是渲染管线的起点，主要在 CPU 上执行，由应用程序主导，图形 API 作为与 GPU 通信的接口。该阶段决定了当前帧要渲染什么，以及如何准备数据：

- 管理与更新场景数据：维护场景图（如层级关系、空间划分结构）、几何模型（顶点/索引）、材质与纹理、光源以及相机参数，并处理动画、物理模拟或碰撞检测等业务逻辑；
- 执行粗粒度可见性剔除：在 CPU 端进行视锥剔除（Frustum Culling）和潜在的遮挡剔除（Occlusion Culling），快速剔除完全不在相机视野内或被遮挡的物体，从而减少后续需要提交给 GPU 的几何数据量；
- 准备渲染状态与资源：计算物体的模型、视图、投影矩阵；绑定所需的着色器程序、纹理资源和常量缓冲区；设置图元装配和光栅化状态；
- 提交绘制命令：将经过剔除和排序的物体放入渲染队列，通过图形 API 向 GPU 发送绘制调用（Draw Call）。

该阶段最终输出的是包含渲染状态、顶点数据及绘制指令的命令列表，供后续的 GPU 管线（几何处理、光栅化等）消费。

&nbsp;

### 2. 几何阶段

几何阶段主要在 GPU 上执行，其处理的基本对象是顶点数据，每个顶点携带若干属性，如位置、法线、纹理坐标、颜色等。

>图元结构决定了以哪种基本的几何表示来进行渲染。一般有：三角形，线段，点。通常使用三角形

该阶段的核心任务是将三维空间中的顶点坐标变换到二维屏幕空间，并将顶点组织成图元，为后续的光栅化做准备。它内部包含以下几个子步骤：

&nbsp;

**1. 顶点着色器**

这是对每个顶点独立执行的一段程序，可编程在 GPU 中并行执行。

顶点之间互相独立，顶点着色器无法访问其他顶点的信息。顶点着色器不能创建或销毁顶点。

主要工作是将顶点从模型空间通过 MVP 矩阵变换到齐次裁剪空间：

- 模型变换：将顶点从各自的局部坐标系转换到统一的世界坐标系

  [在变换法线数据时需要注意，如果存在非均匀缩放变换则要使用矩阵的逆的转置来变换法线](https://www.songho.ca/opengl/gl_normaltransform.html)

- 观察变换：将顶点从世界坐标系转换到观察坐标系，由虚拟相机的位置与朝向决定

- 投影变换：将顶点从观察空间转换到裁剪空间

  视锥体：由上下左右远近六个平面定义。透视投影的视锥体是一个四棱台，近大远小。正交投影的视锥体是一个长方体。

  裁剪空间：为了方便计算，投影矩阵结合齐次坐标 $(x, y, z, w)$ 将可视范围映射到齐次裁剪空间中。裁剪空间内坐标的 $x, y , z$ 分量的范围都在 $[-w, w]$ 之间。透视投影下 $w$ 通常与观察空间深度相关，用于透视除法；正交投影下 $w$ 常为 1。
  
  >OpenGL 风格为 $[-w, w]$，Vulkan/D3D 中 $z$ 为 $[0, w]$。

&nbsp;

顶点着色：在顶点着色器中同样可以进行着色计算。这种着色是逐顶点的，随后在光栅化阶段通过插值得到三角形的内部光照。

该方法效果并不理想，因为各片段的着色信息可能非线性变换的，通过插值不能准确反映。此方法称为高洛德着色。不过计算代价低，一个复杂模型可能只有几万个顶点，在顶点着色器中计算光照计算量只有几万次；如果放在片元着色器中就有上百万次。

&nbsp;

**2. 曲面细分着色器和几何着色器**

这两个阶段属于可编程但非必选环节。

曲面细分着色器利用镶嵌化技术对三角面进行细分，以此来增加三角形面数。常用于生成平滑的曲线曲面，以及实现动态细节层次（LOD）。

几何着色器以完整的图元作为输入（如以三角形的三个顶点作为输入）然后输出对应的图元。可以创建或销毁几何图元，亦可根据输入图元类型扩展为其他更多类型的图元。

&nbsp;

**3. 图元装配**

图元装配 (Primitive Assembly) 将顶点数据组装成指定的图元。这一阶段由 GPU 硬件固定管线执行，不可编程。

>几何阶段典型的执行顺序：顶点着色器 → (曲面细分着色器) → 图元装配 → (几何着色器) → 裁剪 → 透视除法 → 屏幕映射

&nbsp;

**4. 裁剪**

裁剪发生在投影变换之后，透视除法之前，即在齐次裁剪空间中进行。

完全在裁剪空间内的图元保留；完全在外的舍弃；部分在内的则被切掉空间外的部分，并生成新的顶点。

&nbsp;

**5. 透视除法**

顶点坐标除以 $w$ 分量，将齐次坐标转化为归一化设备坐标 (NDC)。此时的空间被称为标准视体 (CVV)，坐标范围通常在 $[−1,1]$ 之间。

>OpenGL 中为 $[-1, 1]$，Vulkan/D3D 中 $z$ 为 $[0, 1]$。

&nbsp;

**6. 屏幕映射**

将 NDC 的 $x, y$ 从 $[−1,1]$ 映射到屏幕像素坐标 $[0,w]$ 和 $[0,h]$（$w, h$ 为屏幕宽高）。

屏幕映射不对 $z$ 坐标作处理，NDC 中的 $z$ 值将用于后续的深度测试。

&nbsp;

**7. 背面剔除**

剔除背对摄像机的图元，利用三角形顶点点序来确定正面和背面。OpenGL 默认认为 ccw(counter-clockwise) 是正面，D3D 默认 CW 正面，Vulkan 需要显式配置。

渲染透明或者半透明物体时，使用背面剔除会出现问题。因为此时可以看到物体的背面。

发生在图元装配之后，光栅化之前。而具体阶段没有固定，它会因图形API和硬件实现的不同而有所变化。在 Vulkan 中由光栅化状态配置。

>背面剔除是基于图元的朝向（顶点环绕顺序）进行的，因此它必然发生在图元被组装成三角形之后。

&nbsp;

### 3. 光栅化阶段

光栅化阶段接收来自几何阶段的图元数据，将连续的几何图元离散化为屏幕上的片元 (Fragment)。

片元只是像素的候选者。它包含了颜色、深度以及纹理坐标等插值后的数据，只有通过了后续的各项测试，才会真正成为屏幕上的像素。

过程会遍历三角形，寻找三角形所覆盖的所有像素中心点，对覆盖的像素，利用三角形的顶点信息进行插值，生成该像素对应的片元数据。遍历完成后，输出一个片元序列。由于物体重叠，同一屏幕像素位置可能会生成多个来自不同三角形的片元。

例如一个三角形覆盖了 10 个像素中心，就生成约 10 个片元。每个片元携带在屏幕上对应的二维坐标，深度，三角形顶点属性在该位置插值后的结果等。

通常来说片元的数量大大多于原始顶点数，且高分辨率、overdraw 严重时会更多，所以高洛德着色通常更廉价。但并非绝对，低分辨率、高模、小三角形、大量实例化时，顶点数量也可能会更多。

&nbsp;

### 4. 像素处理阶段

接收来自光栅化阶段的片元序列，最终决定屏幕每个像素的颜色。通常包括片元着色器、测试与混合。

&nbsp;

**片元着色器**

接收插值后的片元数据，逐片元计算最终着色（如纹理采样、光照计算、阴影等）。片元之间互不影响，可高效并行执行。

&nbsp;

**测试与混合**

测试：包括深度测试（判断片元是否被前方物体遮挡）、模板测试（控制渲染区域）、Alpha 测试（透明度丢弃）等。未通过测试的片元将被直接丢弃。

混合 ：通过的片元，如果是半透明的，会将其颜色与帧缓存中已有的像素颜色按一定规则进行混合；如果是不透明的，则直接覆盖。

完成所有处理后，颜色值写入帧缓存，最终显示在屏幕上。

&nbsp;

## 5. GPU 与可编程管线

### 1. 固定管线

图形硬件最初以固定功能管线实现渲染：顶点变换，光照等计算由专用硬件逻辑执行，开发者只能调整矩阵、光源、材质等参数，表达范围受限。

2001年 GeForce 3 首次引入可编程顶点着色器，随后数年可编程着色器逐步支持流控制和高级语言的通用编程性。当今，渲染管线中的顶点处理、像素着色等已经完全可编程；而裁剪、三角形设置与遍历、屏幕映射，以及深度、模板测试、混合等难以程序化的操作仍由固定功能或可配置的专用硬件执行。

&nbsp;

### 2. SIMT

GPU 有数千个小型运算核心，并行度极高但每个核心的能力如分支预测、乱序执行等被大幅简化。

GPU 的执行模型为 SIMT（单指令多线程）。GPU 以 warp (NVIDIA, 32 线程) 或 wavefront/wave (AMD, 通常 32 或 64 线程) 为单位调度执行。

一个 warp 内的所有线程共享同一个程序计数器和取指/译码单元，在同一时刻只能执行同一条指令。所以当一个 warp 内部发生 `if else` 分歧时，如果两条路径都要执行，那么分歧路径会被串行地各执行一遍，每次只有对应的部分线程真正生效，其余线程空转。执行时间逻辑上是两条路径耗时之和，而非 CPU 中的 max。

尽管 2017 年后 Volta 架构引入了独立线程调度（ITS），`if` 和 `else` 可以交错执行，而不必严格串行。但无法让不同线程同一时刻执行不同指令这一根本限制没有改变，执行资源仍然按 warp 粒度分配，分歧路径降低效率。

&nbsp;

因此，在图形着色器中需要注意以下原则：

- 顶点、片元之间互相独立。着色器不能访问邻接顶点的数据，邻接信息要么提前烘焙进属性，要么放在 texture 中读取
- 分支昂贵。shader 优化中，常见手段就是减少分支、把分支改成无分支的算术（如 mix/step/掩码乘法），或让相邻数据尽量走同一路径。
- 注意数据规整。连续线程访问连续内存时,显存带宽利用率最高。

&nbsp;

## 6. 图形 API 

图形 API 是一套预定义的函数、数据结构、协议和工具的集合。它是连接应用程序和图形硬件的桥梁。

图形 API 规定了应用程序如何向 GPU 发出命令，以及 GPU 需要提供哪些功能。基于这份相同的协议， GPU 制造商和应用程序的开发者开发的产品就能兼容。如果没有图形 API，那么意味着开发者不得不为每一款特定的 GPU 编写机器码，成本巨大。

&nbsp;

### 1. 演进

**1. 固定功能 API**：渲染管线功能固定，开发者者只能通过 API 调整一些预设参数，但无法改变 GPU 实际执行的计算。如 OpenGL 1.x / Direct3D 7 (1993 - 2001)。

**2.隐式管理 API **：着色器可编程，开发者可以自定义出复杂的渲染效果。驱动负责分配内存、管理状态、翻译指令、校验错误、同步等诸多职责。这种隐式设计虽然让开发者使用简单，但使得驱动需要猜测应用意图，且只能进行单线程提交，应用侧难以充分利用多核。如 OpenGL 2-4 / D3D9 - 11 (2001 - 2015)。

**3. 显式控制 API**：将内存管理、多线程同步等责任交还给开发者，从而换取更低的 CPU 开销、更可预测的性能和更好的多核利用效果。如 DirectX12(2015), Vulkan (2016)。

&nbsp;

### 2. Vulkan 的显式控制

Vulkan 的显式控制和更老的图形 API 对比主要体现在以下层面：

1. 内存管理：从自动分配到手动绑定

   在 OpenGL 中，创建一个纹理，驱动会为其自动分配显存，开发者无需关心细节；

   在 Vulkan 中，首先需要查询设备支持的内存类型，如仅 GPU 可见的 `DEVICE_LOCAL` 或 CPU 可见的 `HOST_VISIBLE`，然后显式分配一大块原生内存。之后，还需要将这块内存显式地绑定到图像或者缓冲区上。

   这样的显式控制让开发者能够精确控制内存布局，实现内存别名（Aliasing）等高级优化，降低内存占用。

2. 同步机制：从隐式处理到手动同步

   OpenGL 会自动处理资源间的读写依赖，保证命令按正确顺序执行。

   在 Vulkan 中，同步主要是应用程序的责任，因为命令在 GPU 上的执行顺序默认是未定义的。Vulkan 中提供五种显式同步原语使得开发者能够精确控制：

   - Fences（栅栏）：用于 CPU 与 GPU 之间的同步，让 CPU 等待 GPU 完成工作；
   - Semaphores（信号量）：用于多个 GPU 队列之间的同步，控制不同队列的访问顺序；
   - Events（事件）：提供细粒度的同步，可在命令缓冲内外发出信号或等待，用于单个队列内的控制；
   - Pipeline Barriers（管线屏障）：在命令缓冲内部的特定点进行同步，主要用于控制同一队列内资源的读写依赖和图像布局转换；
   - Render Pass Objects（渲染通道对象）：提供内置的同步框架，可以更高效地表达附件（如颜色、深度缓冲）的依赖关系。

3. 状态管理：从动态修改到静态管线对象

   OpenGL 是一个巨大的状态机。可以随时修改混合、深度测试等状态，驱动会为此付出状态切换的开销。

   Vulkan 则采用静态管线对象的概念。在创建管线时，一次性、完整地指定所有渲染状态（着色器、顶点格式、混合模式等），之后这个管线对象就是不可变的。要改变状态，必须创建一个新的管线对象。虽然增加了前期的工作，但避免了运行时的状态切换开销，性能更可预测。

4. 命令提交：从即时执行到预录制与提交

   OpenGL 的 API 调用（如 `glDrawArrays`）会直接触发绘制，驱动在后台管理命令流。

   Vulkan 则采用预录制、后提交的模式，所有的绘制、内存传输等命令，都需要显式地录制到一个命令缓冲区中；录制完成后，需要在合适的时机将这个命令缓冲区显式地提交到一个队列，等待 GPU 执行。

   这种模式原生支持多线程，可以让多个线程并行地录制不同的命令缓冲区，从而充分利用多核 CPU。

5. 渲染通道与帧缓冲：显式定义与绑定

   在 OpenGL 中，可以直接将纹理附加到帧缓冲，其布局转换由驱动隐式管理。

   Vulkan 则要求先定义一个渲染通道，用它来声明本次渲染使用哪些附件、加载与存储行为以及子通道的依赖关系。然后创建帧缓冲对象。并将具体的图像视图显式地绑定到渲染通道定义的附件槽位上。

&nbsp;

### 3. Vulkan 对象模型

<img src = "https://raw.githubusercontent.com/Zwei-Reverberate/Blog-Images/refs/heads/master/Vulkan%20%E5%AD%A6%E4%B9%A0%E7%AC%94%E8%AE%B0/1.1.png">

`VkInstance` 进程级唯一，代表应用与 Vulkan 建立的会话。

Vulkan 中所有对象都有明确的生命周期归属关系，父对象销毁前必须先销毁子对象。

&nbsp;

## 7. 现代渲染引擎架构分层

一个典型的引擎分层：

<img src = "https://raw.githubusercontent.com/Zwei-Reverberate/Blog-Images/refs/heads/master/Vulkan%20%E5%AD%A6%E4%B9%A0%E7%AC%94%E8%AE%B0/1.2.png"  height = 600>

在 vwzrender 中，也会采用此种分层方式。

&nbsp;

# 2. 变换

在 vwzrender 中，使用 glm 进行向量和矩阵运算。

&nbsp;

## 1. 向量

向量是既有大小又有方向的量。在坐标定义中，向量表示为一组有序实数。如图形学中最常使用的三维向量 $\mathbf{v} = (x, y , z)$。glm 中使用 3 个 `float` 表示：

```c++
const glm::vec3 a(1.0f, 2.0f, 3.0f);
```

&nbsp;

**长度与归一化**

向量的长度，亦称为向量的模：$|\mathbf{v}| = \sqrt{x^2 + y^2 + z^2}$。

把一个向量除以自身长度，得到同方向、长度为 1 的单位向量，此操作名为归一化：$\hat{\mathbf{v}} = \frac{\mathbf{v}}{|\mathbf{v}|}$。

&nbsp;

**点积**

设向量 $\mathbf{a} = (a_x, a_y, a_z)$，$\mathbf{b} = (b_x, b_y, b_z)$，则它们的点积为：
$$
\mathbf{a} \cdot \mathbf{b} = a_x b_x + a_y b_y + a_z b_z = |\mathbf{a}| |\mathbf{b}| \cos\theta
$$
两单位向量的点乘为两向量夹角的余弦，值范围在 $[-1, 1]$，描述两单位向量的接近程度。

&nbsp;

**叉积**

向量叉积通常只在三维欧氏空间中讨论，设向量 $\mathbf{a} = (a_x, a_y, a_y)$，$\mathbf{b} = (b_x, b_y, b_y)$，则它们的叉积为：
$$
\mathbf{a} \times \mathbf{b} = \begin{pmatrix} a_y b_z - a_z b_y \\ a_z b_x - a_x b_z \\ a_x b_y - a_y b_x \end{pmatrix}
$$
叉积结果仍为三维向量，同时有以下性质：

- $\mathbf{a} \times \mathbf{b}$ 同时垂直于 $\mathbf{a}$ 和 $\mathbf{b}$
- $\mathbf{a} \times \mathbf{b} = -(\mathbf{b} \times \mathbf{a})$
- $|\mathbf{a} \times \mathbf{b}| = |\mathbf{a}| |\mathbf{b}| \sin\theta$，其中 $θ∈[0,π]$ 是两向量夹角
- $\mathbf{a} \times \mathbf{a} = \mathbf{0}$

&nbsp;

叉积是赝向量；它的轴向量表示和方向定则依赖空间定向。右手系和左手系结果不同。

&nbsp;

## 2. 矩阵

图形学中，矩阵是变换的数学表示。

可以通俗理解为输入一个向量，经过矩阵变换后输出一个向量。本文约定使用列向量，变换写为左乘：
$$
\mathbf{v}' = \mathbf{M}\mathbf{v}
$$
&nbsp;

## 3. 齐次坐标

齐次坐标是不同于欧式坐标的坐标表示法，它在欧式坐标的基础上再增广一个 $w$ 维度。本质上是把欧氏空间嵌入射影空间，从而统一表示点、方向、无穷远点以及透视投影。

对于三维欧式坐标 $(x, y, z)$，其齐次坐标为 $(x, y, z, w)$：

- $w = 0$ 时，该坐标表示方向，或无穷远点，不受平移影响
- $w = 1$ 时，该坐标表示点，受平移影响
- $ w \neq 0$ 时，可归一化为 $(\frac{x}{w}, \frac{y}{w}, \frac{z}{w}, 1)$

>齐次坐标的数学来源是射影几何。欧氏空间中两条平行线没有交点；在射影平面中，它们交于一个无穷远点。

&nbsp;

**齐次坐标的重要意义在于能够使用矩阵乘法统一处理仿射变换和透视投影**。

&nbsp;

### 1. 线性变换

线性变换是保持向量空间结构的变换，保持向量加法和数乘运算，对于任意向量 $\mathbf{u}$ 和 $\mathbf{v}$，以及线性变换 $\mathbf{A}$，有：
$$
A(\mathbf{u} + \mathbf{v}) = A(\mathbf{u}) + A(\mathbf{v})
$$

$$
A(c \cdot \mathbf{u}) = c \cdot A(\mathbf{u})
$$

线性变换的几何特征的原点不动。缩放、旋转、反射等是线性变换。这些变换可以使用矩阵乘法来表示。

>原点不动是指在线性变换下，向量空间的原点被映射到它自己，即 $\mathbf{A} \mathbf{0} = \mathbf{0}$；例如设平移变换为 $\mathbf{T(x)} = \mathbf{x} + \mathbf{b}$，则 $\mathbf{T(0)} = \mathbf{b} \neq \mathbf{0}$，显然也不满足加法封闭和数乘封闭性，所以平移不是线性变换。

 &nbsp;

### 2. 仿射变换

仿射变换是一类包括线性变换和平移变换的变换。仿射变换可以用以下形式表示：
$$
\mathbf{v}' = A\mathbf{v} + \mathbf{T}
$$
其中，$A$ 是线性变换矩阵，$\mathbf{T}$ 是平移向量。仿射变换在几何意义上包括了缩放、旋转、平移和剪切变换。

为了使得所有仿射变换都可以用矩阵乘法来统一处理，将 $\mathbf{v}$ 升维成齐次坐标 $(x, y, z, 1)^T$，仿射变换可以表示为 4x4 矩阵：
$$
M = \begin{pmatrix}
A & \mathbf{T} \\
\mathbf{0}^T & 1
\end{pmatrix}
$$
应用该矩阵到齐次坐标上：
$$
\begin{pmatrix}
A & \mathbf{T} \\
\mathbf{0}^T & 1
\end{pmatrix}
\begin{pmatrix}
x \\
y \\
z \\
1
\end{pmatrix}
=
\begin{pmatrix}
A \begin{pmatrix}
x \\
y \\
z
\end{pmatrix} + \mathbf{T} \\
1
\end{pmatrix}
$$
&nbsp;

## 4. 模型变换

建模时常常以自身原点为中心，为局部坐标。模型变换是将对象从其本地坐标系转换到世界坐标系的过程。

变换主要包括平移、旋转和缩放。

&nbsp;

###  1. 缩放

缩放变换是通过改变对象的大小来实现的。对于一个三维点 $(x, y, z)$ ，如果要在 $x$, $y$, $z$ 方向分别缩放 $s_x$、$s_y$、$s_z$ 倍，则其缩放矩阵 $\mathbf{S}$ 为：
$$
\mathbf{S} = \begin{pmatrix}
s_x & 0 & 0 & 0 \\
0 & s_y & 0 & 0 \\
0 & 0 & s_z & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
应用该缩放矩阵后，点 $(x, y, z, 1)^T$变为：
$$
\begin{pmatrix}
s_x & 0 & 0 & 0 \\
0 & s_y & 0 & 0 \\
0 & 0 & s_z & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
\begin{pmatrix}
x \\
y \\
z \\
1
\end{pmatrix}
=
\begin{pmatrix}
s_x \cdot x \\
s_y \cdot y \\
s_z \cdot z \\
1
\end{pmatrix}
$$
&nbsp;

### 2. 旋转

先考虑二维旋转，三维旋转是二维旋转的推广。

二维旋转矩阵用于表示平面内的旋转变换。假设我们要将一个点 $(x, y)$  绕原点逆时针旋转一个角度 $\theta$。为了推导旋转矩阵，我们可以使用基本的三角函数关系。

考虑一个点 $P(x, y)$  在平面上绕原点逆时针旋转 $\theta$ 后的新坐标 $P'(x', y')$。根据旋转的定义和三角函数关系，可以写出以下方程：
$$
x' = x \cos\theta - y \sin\theta \\
y' = x \sin\theta + y \cos\theta
$$

----

**推导**

设原始点 $P(x, y)$  绕原点 $O$  旋转角度 $\theta$ 后到达新点 $P'(x', y')$。

设点 $P(x, y)$ 的极坐标表示为 $(r, \phi)$，其中 $r = \sqrt{x^2 + y^2}$ 是点 $P$ 到原点的距离，$\phi$ 是点 $P$ 与 $x$ 轴正方向的夹角。

则旋转角度 $\theta$ 后，新点 $P'$ 的极坐标表示为 $(r, \phi + \theta)$

使用极坐标与直角坐标的转换关系，有：
$$
x' = r \cos(\phi + \theta) \\
y' = r \sin(\phi + \theta)
$$
展开，得：
$$
x' = x \cos\theta - y \sin\theta \\
y' = x \sin\theta + y \cos\theta
$$

----

写成矩阵乘法形式：
$$
\begin{pmatrix}
x' \\
y'
\end{pmatrix}
=
\begin{pmatrix}
\cos\theta & -\sin\theta \\
\sin\theta & \cos\theta
\end{pmatrix}
\begin{pmatrix}
x \\
y
\end{pmatrix}
$$
二维旋转矩阵 $\mathbf{R(\theta)}$ 即：
$$
\mathbf{R(\theta)} = \begin{pmatrix}
\cos\theta & -\sin\theta \\
\sin\theta & \cos\theta
\end{pmatrix}
$$
&nbsp;

三维旋转变换是通过绕某个轴旋转一个角度来实现的，分别推导绕 $x$ 轴、$y$ 轴、 $z$ 轴和任意轴的旋转矩阵。

&nbsp;

**绕 $x$ 轴旋转**

对于绕 $x$ 轴旋转一个角度 $\theta$，旋转矩阵 $\mathbf{R_x}$ 为：
$$
R_x = \begin{pmatrix}
1 & 0 & 0 & 0 \\
0 & \cos\theta & -\sin\theta & 0 \\
0 & \sin\theta & \cos\theta & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
应用该旋转矩阵后，点 $(x, y, z, 1)^T$ 变换为：
$$
\begin{pmatrix}
1 & 0 & 0 & 0 \\
0 & \cos\theta & -\sin\theta & 0 \\
0 & \sin\theta & \cos\theta & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
\begin{pmatrix}
x \\
y \\
z \\
1
\end{pmatrix} 
= \begin{pmatrix}
x \\
y \cdot \cos\theta - z \cdot \sin\theta \\
y \cdot \sin\theta + z \cdot \cos\theta \\
1
\end{pmatrix}
$$
&nbsp;

**绕 $y$ 轴旋转**

对于绕 $y$ 轴旋转一个角度 $\theta$，旋转矩阵 $\mathbf{R_y}$ 为：
$$
\mathbf{R_y} = \begin{pmatrix}
\cos\theta & 0 & \sin\theta & 0 \\
0 & 1 & 0 & 0 \\
-\sin\theta & 0 & \cos\theta & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
应用该旋转矩阵后，点 $(x, y, z, 1)^T$ 变换为：
$$
\begin{pmatrix}
\cos\theta & 0 & \sin\theta & 0 \\
0 & 1 & 0 & 0 \\
-\sin\theta & 0 & \cos\theta & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
\begin{pmatrix}
x \\
y \\
z \\
1
\end{pmatrix}
=
\begin{pmatrix}
x \cdot \cos\theta + z \cdot \sin\theta \\
y \\
-x \cdot \sin\theta + z \cdot \cos\theta \\
1
\end{pmatrix}
$$
&nbsp;

**绕 $z$ 轴旋转**

对于绕 $z$ 轴旋转一个角度 $\theta$，旋转矩阵 $\mathbf{R_z}$ 为：
$$
\mathbf{R_z} = \begin{pmatrix}
\cos\theta & -\sin\theta & 0 & 0 \\
\sin\theta & \cos\theta & 0 & 0 \\
0 & 0 & 1 & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
应用该旋转矩阵后，点 $(x, y, z, 1)^T$ 变为：
$$
\begin{pmatrix}
\cos\theta & -\sin\theta & 0 & 0 \\
\sin\theta & \cos\theta & 0 & 0 \\
0 & 0 & 1 & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
\begin{pmatrix}
x \\
y \\
z \\
1
\end{pmatrix}=
\begin{pmatrix}
x \cdot \cos\theta - y \cdot \sin\theta \\
x \cdot \sin\theta + y \cdot \cos\theta \\
z \\
1
\end{pmatrix}
$$
&nbsp;

**绕任意轴旋转**

要研究的问题为：绕经过原点且方向为单位向量 $\mathbf{u} = (u_x, u_y, u_z)$ 的轴旋转一个角度 $\theta$，计算出其变换矩阵 $\mathbf{R}$。

>如果旋转轴不经过原点，设 $A$ 为旋转轴上一点，则可先将 $A$ 平移到原点，其平移矩阵为 $\mathbf{T}(-A)$，再进行旋转，最后平移回来，即变换矩阵为：$\mathbf{H} = \mathbf{T}(A) · \mathbf{R} ·\mathbf{T}(-A)$。

对于 $\mathbf{R}$ 有两种计算方案，一种是将其分解为基本的三轴旋转，二是直接使用罗德里格斯公式。后者计算量更小。

----

**三轴旋转**

首先将旋转轴对齐到某一个坐标轴，这里以 $z$ 轴为例。而将旋转轴 $\mathbf{u}$ 对齐 $z$ 轴，可以通过两个旋转实现：

- 先绕 $y$ 轴旋转角度 $\beta$，使得旋转轴落在 $xz$ 平面上，$\beta = \arctan\left(\frac{u_y}{u_x}\right)$，旋转矩阵为：
  $$
  \mathbf{R}_y(\beta) = \begin{pmatrix}
  \cos\beta & 0 & \sin\beta \\
  0 & 1 & 0 \\
  -\sin\beta & 0 & \cos\beta
  \end{pmatrix}
  $$

- 再绕 $x$ 轴旋转角度 $\alpha$，使得旋转轴与 $z$ 轴对齐，$\alpha = \arctan\left(\frac{u_x}{u_z}\right)$，旋转矩阵为：
  $$
  \mathbf{R}_x(\alpha) = \begin{pmatrix}
      1 & 0 & 0 \\
      0 & \cos\alpha & -\sin\alpha \\
      0 & \sin\alpha & \cos\alpha
      \end{pmatrix}
  $$

组合上述两步旋转，得到将旋转轴对齐 $z$ 轴的矩阵：$\mathbf{R}_{align} = \mathbf{R}_x(\alpha) \mathbf{R}_y(\beta)$。

现在绕 $z$ 轴旋转角度 $\theta$，旋转矩阵为：
$$
\mathbf{R}_z(\theta) = \begin{pmatrix}
\cos\theta & -\sin\theta & 0 \\
\sin\theta & \cos\theta & 0 \\
0 & 0 & 1
\end{pmatrix}
$$
最后，为了恢复旋转轴到原始位置，需要逆转之前的对齐操作，通过应用逆矩阵来实现。最终的结果为：
$$
\mathbf{R} = \mathbf{R}_y(-\beta) \mathbf{R}_x(-\alpha) \mathbf{R}_z(\theta) \mathbf{R}_x(\alpha) \mathbf{R}_y(\beta)
$$

----

**罗德里格斯公式**

罗德里格斯公式是一种直接计算绕任意轴旋转的旋转矩阵的方法。公式如下：
$$
\mathbf{R(u, \theta)} = \mathbf{I} + \sin\theta \mathbf{K} + (1 - \cos\theta) \mathbf{K}^2
$$
其中 $\mathbf{I}$ 是 3 x 3 单位矩阵。$\mathbf{K}$ 是根据旋转轴 $\mathbf{u} = (u_x, u_y, u_z)$ 构造的反对称矩阵：
$$
\mathbf{K} = \begin{pmatrix}
    0 & -u_z & u_y \\
    u_z & 0 & -u_x \\
    -u_y & u_x & 0
    \end{pmatrix}
$$

带入公式，可直接得到旋转矩阵：
$$
\mathbf{R} = \begin{pmatrix}
 \cos\theta + u_x^2(1 - \cos\theta) & u_x u_y (1 - \cos\theta) - u_z \sin\theta & u_x u_z (1 - \cos\theta) + u_y \sin\theta \\
 u_y u_x (1 - \cos\theta) + u_z \sin\theta & \cos\theta + u_y^2 (1 - \cos\theta) & u_y u_z (1 - \cos\theta) - u_x \sin\theta \\
 u_z u_x (1 - \cos\theta) - u_y \sin\theta & u_z u_y (1 - \cos\theta) + u_x \sin\theta & \cos\theta + u_z^2 (1 - \cos\theta)
 \end{pmatrix}
$$

----

### 3. 平移

平移变换是通过移动对象的位置来实现的。对于一个三维点 $(x, y, z)$，如果要在 $x、y、z$ 方向分别平移 $t_x$、$t_y$、$t_z$，则其平移矩阵 $\mathbf{T}$ 为：
$$
\mathbf{T} = \begin{pmatrix}
1 & 0 & 0 & t_x \\
0 & 1 & 0 & t_y \\
0 & 0 & 1 & t_z \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
应用该平移矩阵后，点 $(x, y, z, 1)^T$ 变为：
$$
\begin{pmatrix}
1 & 0 & 0 & t_x \\
0 & 1 & 0 & t_y \\
0 & 0 & 1 & t_z \\
0 & 0 & 0 & 1
\end{pmatrix}
\begin{pmatrix}
x \\
y \\
z \\
1
\end{pmatrix}
=
\begin{pmatrix}
x + t_x \\
y + t_y \\
z + t_z \\
1
\end{pmatrix}
$$
&nbsp;

&nbsp;

常见的模型变换通常按照缩放、旋转、平移的顺序进行：$\mathbf{M} = \mathbf{T} \cdot \mathbf{R} \cdot \mathbf{S}$（列向量与左乘约定），但并非绝对，具体的顺序取决于实际的应用场景。

&nbsp;

## 5. 视图变换

视图变换是将顶点从世界坐标系转换到观察坐标系（视图坐标系）的过程。由一次平移变换和一次旋转变换组成。

&nbsp;

**平移变换**

假设相机的位置在世界坐标系中为 $C = (c_x, c_y, c_z)$。需要的平移变换矩阵 $\mathbf{T}$ 将世界坐标系原点平移到相机位置，使相机位置成为新的原点：
$$
\mathbf{T} = \begin{pmatrix}
1 & 0 & 0 & -c_x \\
0 & 1 & 0 & -c_y \\
0 & 0 & 1 & -c_z \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
&nbsp;

**旋转变换**

将世界坐标系旋转到相机方向，使相机方向与视图坐标系的轴对齐。

此处采用右手系的视图坐标系约定：$+x$ 轴对应相机的右方向，$+y$ 轴对应相机的上方向，相机看向 $-z$ 轴。

相机的朝向由三个相互正交的单位向量决定：

- 视线方向（forward）$\mathbf{f}$：
  $$
  \mathbf{f} = \frac{C_{target} - C}{\|C_{target} - C\|}
  $$
  其中 $C_{target}$ 是相机看向的目标点。

- 相机右方向（right）$\mathbf{r}$：
  $$
  \mathbf{r} = \frac{\mathbf{f} \times \mathbf{u_{world}}}{\|\mathbf{f} \times \mathbf{u_{world}}\|}
  $$
  其中 $\mathbf{u_{world}}$ 是世界坐标系的上方向（通常取 $(0, 1, 0)$）。

- 相机上方向（up）$\mathbf{u}$：
  $$
  \mathbf{u} = \mathbf{r} \times \mathbf{f}
  $$

> 另一种等价写法是取 $\mathbf{g} = C - C_{target}$（指向相机后方），此时配套公式为 $\mathbf{r} = \mathbf{u_{world}} \times \mathbf{g}$、$\mathbf{u} = \mathbf{g} \times \mathbf{r}$，旋转矩阵的第三行直接放 $\mathbf{g}$，两种写法得到的矩阵完全一致。
>
> 但两套公式不能混用。例如 $\mathbf{f}$ 指向目标时，若 $\mathbf{r}$ 误按 $\mathbf{u_{world}} \times \mathbf{f}$ 计算，得到的是相机的左方向；再加上第三行放的是 $\mathbf{f}$ 而非 $-\mathbf{f}$，相机看向了 $+z$——整个视图坐标系相比正确结果差一个绕 $y$ 轴的 $180^\circ$ 旋转，与后续投影变换的约定不再匹配，渲染结果会前后、左右颠倒。此外，DirectX 的传统左手约定中相机看向 $+z$，基向量的计算顺序也与此处不同，不能直接照搬。
>
> $\mathbf{f}$ 与 $\mathbf{u_{world}}$ 不能共线，否则叉乘得到零向量无法归一化，即相机不能正好垂直俯视或仰视，遇到这类朝向时需要另行指定一个不共线的参考上方向。

----

**推导**

所求的旋转矩阵 $\mathbf{R}$ 应把相机的三个朝向向量分别映射到视图坐标系的对应坐标轴上，所以 $\mathbf{R}$ 需满足：
$$
\mathbf{R} ·\mathbf{r} = \begin{pmatrix} 1 \\ 0 \\ 0 \end{pmatrix}, \quad
\mathbf{R} · \mathbf{u} = \begin{pmatrix} 0 \\ 1 \\ 0 \end{pmatrix}, \quad
\mathbf{R}· (-\mathbf{f}) = \begin{pmatrix} 0 \\ 0 \\ 1 \end{pmatrix}
$$
将 $\mathbf{r}$、$\mathbf{u}$、$-\mathbf{f}$ 按行排成矩阵。

例如当该矩阵乘以 $\mathbf{r}$ 时，三个分量分别为各行与 $\mathbf{r}$ 的点乘，由三个向量的单位正交性：
$$
\begin{pmatrix}
\mathbf{r} \cdot \mathbf{r} \\
\mathbf{u} \cdot \mathbf{r} \\
(-\mathbf{f}) \cdot \mathbf{r}
\end{pmatrix}
=
\begin{pmatrix}
1 \\
0 \\
0
\end{pmatrix}
$$
对 $\mathbf{u}$ 与 $-\mathbf{f}$ 同理。

因此将三个基向量按行排列（写成齐次坐标下的 4 x 4 形式）即得旋转矩阵：
$$
\mathbf{R} = \begin{pmatrix}
r_x & r_y & r_z & 0 \\
u_x & u_y & u_z & 0 \\
-f_x & -f_y & -f_z & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
$$

----

视图变换矩阵 $\mathbf{V}$ 是先应用平移、再应用旋转的组合（列向量与左乘约定）：
$$
\mathbf{V} = \mathbf{R} \cdot \mathbf{T}
$$
即：
$$
\mathbf{V} = \begin{pmatrix}
r_x & r_y & r_z & 0 \\
u_x & u_y & u_z & 0 \\
-f_x & -f_y & -f_z & 0 \\
0 & 0 & 0 & 1
\end{pmatrix}
\begin{pmatrix}
1 & 0 & 0 & -c_x \\
0 & 1 & 0 & -c_y \\
0 & 0 & 1 & -c_z \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
展开得：
$$
\mathbf{V} = \begin{pmatrix}
r_x & r_y & r_z & -(r_x c_x + r_y c_y + r_z c_z) \\
u_x & u_y & u_z & -(u_x c_x + u_y c_y + u_z c_z) \\
-f_x & -f_y & -f_z & f_x c_x + f_y c_y + f_z c_z \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
&nbsp;

## 6. 投影变换

投影变换是将顶点从视图空间转换到齐次裁剪空间的过程，有正交投影和透视投影两种。

&nbsp;

### 1. 裁剪空间

上文已述及，投影变换后的顶点位于齐次裁剪空间 $(x, y, z, w)$，只有各分量满足 $-w \le x, y, z \le w$ 的顶点才位于可视范围内，超出的部分会在透视除法之前被裁剪掉。

对透视投影而言，$w$ 分量保留了视图空间中的深度信息（即到相机的远近），这正是透视除法与深度测试的基础；正交投影下 $w$ 恒为 1。

&nbsp;

### 2. 视锥体

视锥体是投影变换中相机的可视范围，投影变换的本质就是把视锥体内的顶点映射到裁剪空间中。正交投影的视锥体是一个长方体，透视投影的视锥体是一个四棱台。

沿用视图变换一节的约定：视图空间为右手系，相机看向 $-z$。定义视锥体的参数为：

- 左右上下边界 $l$、$r$、$b$、$t$：均为近平面上的坐标
- 近平面与远平面距离 $n$、$f$（$0 < n < f$）：近平面位于 $z = -n$，远平面位于 $z = -f$

> 一些资料采用相机看向 $+z$、近平面位于 $z = +n$ 的约定（DirectX 的传统左手约定即如此），推导出的投影矩阵符号与本节不同。本节的视图变换让相机看向 $-z$，因此投影也必须使用这里的一套约定，二者不能混用。

对于透视投影的视锥体，也可以使用垂直视场角 $fovY$ 与纵横比 $Aspect \ Ratio$ 来定义，它们与边界的关系为：
$$
t = n \tan{\frac{fovY}{2}} \ \ \ \ \ \ r = t \cdot aspect
$$

<img src = "https://raw.githubusercontent.com/Zwei-Reverberate/Blog-Images/refs/heads/master/Vulkan%20%E5%AD%A6%E4%B9%A0%E7%AC%94%E8%AE%B0/2.1.jpg">

&nbsp;

### 3. 正交投影

正交投影保持平行线与比例，对象不会因远近而改变大小。其视锥体是长方体 $[l, r] \times [b, t] \times [-f, -n]$。

为了方便说明，先忽略裁剪空间的 $w$ 分量，将其视作范围在 $[-1, 1]$ 的标准立方体。为了将长方体内的顶点 $(x, y, z)$（$-f \le z \le -n$）映射到标准立方体中，需要两步操作：

1. 平移：将长方体的中心平移到原点

   长方体的中心在三个方向上分别为 $\frac{r+l}{2}$、$\frac{t+b}{2}$、$-\frac{n+f}{2}$，所以平移矩阵为：
   $$
   \mathbf{T} = \begin{pmatrix}
   1 & 0 & 0 & -\frac{r+l}{2} \\
   0 & 1 & 0 & -\frac{t+b}{2} \\
   0 & 0 & 1 & \frac{n+f}{2} \\
   0 & 0 & 0 & 1
   \end{pmatrix}
   $$

2. 缩放：将三个方向的范围伸缩到 $[-1, 1]$
   $$
   \mathbf{S} = \begin{pmatrix}
   \frac{2}{r-l} & 0 & 0 & 0 \\
   0 & \frac{2}{t-b} & 0 & 0 \\
   0 & 0 & \frac{2}{n-f} & 0 \\
   0 & 0 & 0 & 1
   \end{pmatrix}
   $$

   以左右边界为例：视锥体中左右范围长度为 $r-l$，标准立方体则为 $1-(-1)=2$，所以伸缩因子为 $\frac{2}{r-l}$。注意 $z$ 方向的伸缩因子 $\frac{2}{n-f}$ 是负数，因为 $z$ 值为负且远平面（$z=-f$）比近平面（$z=-n$）离原点更远；这个负号同时翻转了 $z$ 轴，使近平面映射到 $-1$、远平面映射到 $+1$。

将二者组合起来，正交投影矩阵为：
$$
\mathbf{P}_{ortho} = \mathbf{S} \cdot \mathbf{T} = \begin{pmatrix}
\frac{2}{r-l} & 0 & 0 & -\frac{r+l}{r-l} \\
0 & \frac{2}{t-b} & 0 & -\frac{t+b}{t-b} \\
0 & 0 & \frac{2}{n-f} & \frac{n+f}{n-f} \\
0 & 0 & 0 & 1
\end{pmatrix}
$$

由于正交投影矩阵的第四行为 $(0, 0, 0, 1)$，变换后的 $w$ 恒为 1，不存在透视除法的问题——正交投影得到的裁剪坐标就是 NDC 坐标。

&nbsp;

### 4. 透视投影

透视投影根据物体距离观察点的远近改变其大小，近大远小，模拟人眼的视觉效果。

我们的思路是先将四棱台挤压成一个长方体，再应用上面的正交投影矩阵。挤压时保持以下事实成立：

- 近平面上的点坐标不变
- 远平面上的点 $z$ 值不变
- 远平面中心点 $(0, 0, -f)$ 坐标不变

&nbsp;

**挤压矩阵**

<img src = "https://raw.githubusercontent.com/Zwei-Reverberate/Blog-Images/refs/heads/master/Vulkan%20%E5%AD%A6%E4%B9%A0%E7%AC%94%E8%AE%B0/2.2.jpg">

设视锥体内的点 $C(x, y, z)$（$z < 0$）。从相机（原点）出发经过 $C$ 的射线与近平面 $z = -n$ 交于 $T(x', y', -n)$，由相似三角形：
$$
\frac{x'}{x} = \frac{n}{-z} \ \ \ \ \ \ \frac{y'}{y} = \frac{n}{-z}
$$
挤压后 $C$ 的 $x, y$ 坐标与 $T$ 相同，即挤压后的点为 $S(\frac{nx}{-z}, \frac{ny}{-z}, z_0)$。利用齐次坐标 $(x, y, z, w)$ 与 $(xw, yw, zw, w)$ 表示同一个点的性质，给 $S$ 整体乘上 $-z$（这个 $-z$ 承担了 $w$ 的角色，透视除法时除以它即可还原）：
$$
S = \begin{pmatrix}
\frac{nx}{-z} \\
\frac{ny}{-z} \\
z_0 \\
1
\end{pmatrix}
=
\begin{pmatrix}
nx \\
ny \\
-z_0 z \\
-z
\end{pmatrix}
$$
$x, y, w$ 三个分量的形式都是已知的，可以直接写出挤压矩阵的第一、二、四行；第三行暂用未知数 $A, B$ 占位：
$$
\mathbf{M} = \begin{pmatrix}
n & 0 & 0 & 0 \\
0 & n & 0 & 0 \\
0 & 0 & A & B \\
0 & 0 & -1 & 0
\end{pmatrix}
$$
利用两个约束确定 $A, B$：

- 近平面上的点挤压后不变：$z = -n$ 时 $z_0 = -n$，第三分量 $-z_0 z = -n^2$，得
  $$
  -An + B = -n^2
  $$

- 远平面上的点 $z$ 值不变：$z = -f$ 时 $z_0 = -f$，第三分量 $-z_0 z = -f^2$，得
  $$
  -Af + B = -f^2
  $$

两式相减解得 $A = n+f$，回代得 $B = nf$。于是挤压矩阵为：
$$
\mathbf{M} = \begin{pmatrix}
n & 0 & 0 & 0 \\
0 & n & 0 & 0 \\
0 & 0 & n+f & nf \\
0 & 0 & -1 & 0
\end{pmatrix}
$$

> 可以验证：近平面上的点 $(x, y, -n, 1)$ 经 $\mathbf{M}$ 变换为 $(nx, ny, -n^2, n)$，除以 $w$ 后仍为 $(x, y, -n)$，坐标不变；远平面中心点 $(0, 0, -f, 1)$ 变换为 $(0, 0, -f^2, f)$，除以 $w$ 后仍为 $(0, 0, -f)$。

最终的透视投影矩阵是挤压矩阵再复合正交投影矩阵：
$$
\mathbf{P}_{persp} = \mathbf{P}_{ortho} \cdot \mathbf{M} =
\begin{pmatrix}
\frac{2}{r-l} & 0 & 0 & -\frac{r+l}{r-l} \\
0 & \frac{2}{t-b} & 0 & -\frac{t+b}{t-b} \\
0 & 0 & \frac{2}{n-f} & \frac{n+f}{n-f} \\
0 & 0 & 0 & 1
\end{pmatrix}
\begin{pmatrix}
n & 0 & 0 & 0 \\
0 & n & 0 & 0 \\
0 & 0 & n+f & nf \\
0 & 0 & -1 & 0
\end{pmatrix}
= \begin{pmatrix}
\frac{2n}{r-l} & 0 & \frac{r+l}{r-l} & 0 \\
0 & \frac{2n}{t-b} & \frac{t+b}{t-b} & 0 \\
0 & 0 & \frac{n+f}{n-f} & \frac{2nf}{n-f} \\
0 & 0 & -1 & 0
\end{pmatrix}
$$
对于左右上下对称（$l=-r$，$b=-t$）的视锥体，代入 $t = n\tan\frac{fovY}{2}$、$r = t \cdot aspect$ 后可以写成使用 $fovY$ 与纵横比的形式：
$$
\mathbf{P}_{persp} = \begin{pmatrix}
\frac{1}{aspect \cdot \tan\frac{fovY}{2}} & 0 & 0 & 0 \\
0 & \frac{1}{\tan\frac{fovY}{2}} & 0 & 0 \\
0 & 0 & \frac{n+f}{n-f} & \frac{2nf}{n-f} \\
0 & 0 & -1 & 0
\end{pmatrix}
$$

注意得到的是范围在 $[-w, w]$ 的裁剪坐标而非 NDC，透视除法后才得到 NDC：$w = -z$ 保留了视图空间中的深度信息。$z$ 方向上近平面映射到 $-1$、远平面映射到 $+1$，这是 OpenGL 风格的约定。

Vulkan 的 NDC 中 $z$ 范围为 $[0, 1]$ 且 $y$ 轴向下，通常的做法仍是先构造上述矩阵，再复合一个 $z$ 重映射与 $y$ 翻转的修正矩阵：
$$
\mathbf{C} = \begin{pmatrix}
1 & 0 & 0 & 0 \\
0 & -1 & 0 & 0 \\
0 & 0 & \frac{1}{2} & \frac{1}{2} \\
0 & 0 & 0 & 1
\end{pmatrix}
\ \ \ \ \ \mathbf{P}_{vk} = \mathbf{C} \cdot \mathbf{P}_{persp}
$$
$\mathbf{C}$ 直接作用在裁剪坐标上：第二行翻转 $y$；第三行使 $z_c' = \frac{z_c + w_c}{2}$，于是透视除法后 $z_{ndc}' = \frac{z_c/w_c + 1}{2} = \frac{z_{ndc}+1}{2}$，恰好把 $[-1,1]$ 重映射到 $[0,1]$；$w$ 保持不变，不影响裁剪与透视除法的其余部分。

顺带地，近平面与远平面的裁剪条件 $-w_c \le z_c \le w_c$ 在该变换后恰好变为 $0 \le z_c' \le w_c$，与 Vulkan 对 $z$ 的裁剪约定一致。若改用视口变换中的负视口高度翻转 $y$，则 $\mathbf{C}$ 的第二行改为恒等，只保留 $z$ 的重映射。

&nbsp;

## 7. 透视除法

透视除法位于渲染管线中裁剪之后、屏幕映射之前。投影变换得到的只是裁剪空间坐标，透视除法才是投影的最后一步。

&nbsp;

透视投影矩阵的第四行 $(0, 0, -1, 0)$，它把视图空间的深度放进了 $w$。在本章的约定下 $w = -z$，相机前方的点 $z < 0$，因此 $w > 0$。透视除法将裁剪坐标的四个分量全部除以 $w$：
$$
\begin{pmatrix}
x_c \\
y_c \\
z_c \\
w_c
\end{pmatrix}
\rightarrow
\begin{pmatrix}
x_c / w_c \\
y_c / w_c \\
z_c / w_c \\
1
\end{pmatrix}
$$
得到归一化设备坐标（NDC），此时顶点位于范围 $[-1, 1]$ 的标准立方体中。透视除法正是透视投影推导中“给 $S$ 整体乘上 $-z$”的逆操作——先整体乘上去，透视除法再整体除回来。

正交投影矩阵的第四行为 $(0, 0, 0, 1)$，$w$ 恒为 1，透视除法是恒等操作，正交投影的裁剪坐标就是 NDC 坐标。

&nbsp;

**透视校正插值**

实现上，透视除法后原始的 $w$ 会被保留下来，因为光栅化阶段的属性插值需要它。

透视投影近大远小，屏幕上的等距分段并不对应三维空间中的等距分段：设三角形两顶点处的某属性（如纹理坐标）为 $a_0$、$a_1$，直接在屏幕空间对它们线性插值，得到的不等于该属性在三维空间中的线性取值——经典症状是贴在地面上的条纹纹理中远处被压弯。

正确做法是对 $\frac{a}{w}$ 与 $\frac{1}{w}$ 分别在屏幕空间做线性插值，再相除恢复，这称为透视校正插值。

&nbsp;

>裁剪发生在齐次裁剪空间而非 NDC 中，有两个原因：
>
>第一，相机背后的点 $z > 0$，故 $w = -z < 0$。如果先做透视除法，$x_c$ 与 $w_c$ 同时为负时其商为正，$\left| x_c / w_c \right| \le 1$ 仍可能成立——相机背后的点会伪装成 NDC 立方体内的点。而在裁剪空间中判断 $\left| x_c \right| \le w_c$ 时，$w \le 0$ 的点天然不满足条件，直接被排除。
>
>第二，在裁剪空间中，$-w \le x \le w$ 等价于 $x + w \ge 0$、$x - w \le 0$ 等线性约束，它们恰好对应视锥体的六个边界面。在齐次坐标上裁剪时，图元与边界的交点可以直接线性插值求出；若先除以 $w$ 再裁剪，插值与交点计算都会出错。

&nbsp;

**深度的非线性**

将透视投影矩阵的第三行代入透视除法（设 $d = -z$ 为点到相机的距离）：
$$
z_{ndc} = \frac{z_c}{w_c} = \frac{\frac{(n+f)d - 2fn}{f-n}}{d} = \frac{(n+f)d - 2nf}{(f-n)d}
$$
这是一个关于 $d$ 的双曲线函数而非线性函数。

以 $n = 1$、$f = 101$ 为例：

- $d = 1$ 时 $z_{ndc} = -1$；$d = 2$ 时 $z_{ndc} = 0.01$；$d = 101$ 时 $z_{ndc} = 1$；

- $[-1, 0.01]$ 这一半的深度范围被耗费在 $[1, 2]$ 这一小段距离上，剩下的 $[2, 101]$ 都挤在 $[0.01, 1]$ 中。

因此深度缓冲的精度在近处高、远处低，远处物体更容易发生深度冲突（z-fighting）。实践中常把近平面取得尽量远来缓解这个问题。

&nbsp;

## 8. 屏幕映射

屏幕映射（Screen Mapping，也称视口变换）是几何阶段的最后一步：将透视除法得到的 NDC 映射到屏幕坐标系中的窗口坐标，之后顶点数据连同其属性进入光栅化阶段。

&nbsp;

**视口**

视口（Viewport）是屏幕上的一个矩形区域，用左下角坐标 $(x_0, y_0)$ 与宽高 $w, h$ 描述。屏幕映射将 NDC 的 $x, y$ 从 $[-1, 1]$ 线性映射到 $[x_0, x_0 + w]$、$[y_0, y_0 + h]$：
$$
x_s = \frac{w}{2} x_{ndc} + x_0 + \frac{w}{2} \ \ \ \ \ \ y_s = \frac{h}{2} y_{ndc} + y_0 + \frac{h}{2}
$$
同时 $z$ 从 $[-1, 1]$ 映射到深度缓冲范围（默认 $[0, 1]$）：
$$
z_d = \frac{1}{2} z_{ndc} + \frac{1}{2}
$$
深度范围可以通过相应的状态设置调整（OpenGL 的 `glDepthRange`，Vulkan 视口中的 `minDepth/maxDepth`），非默认范围常用于分层渲染等技巧。

写成矩阵形式，与本章的其他变换统一：
$$
\mathbf{M}_{viewport} = \begin{pmatrix}
\frac{w}{2} & 0 & 0 & x_0 + \frac{w}{2} \\
0 & \frac{h}{2} & 0 & y_0 + \frac{h}{2} \\
0 & 0 & \frac{1}{2} & \frac{1}{2} \\
0 & 0 & 0 & 1
\end{pmatrix}
$$
不过与前文的变换不同，屏幕映射由固定功能硬件执行，视口参数通过 API 设置，不需要在着色器中构造该矩阵。

&nbsp;

## 9. 代码解读

在 `demo3.cpp` 中进行了一系列变换验证。

&nbsp;

**$z$ 重映射**

项目中并没有复合上文所说的 $z$ 重映射矩阵，而是通过 `addglm.cmake` 中：

```cmake
 # Vulkan 的规范化设备坐标深度范围为 [0, 1](OpenGL 传统为 [-1, 1])
 # 该宏让 glm::perspective / glm::ortho 直接产出 Vulkan 风格深度
 # 挂在 INTERFACE 目标上,所有链接 glm::glm 的翻译单元看到同一套数学约定(ODR 安全)
 target_compile_definitions(glm INTERFACE GLM_FORCE_DEPTH_ZERO_TO_ONE)
```

定义了 `GLM_FORCE_DEPTH_ZERO_TO_ONE`，能够直接产出 Vulkan 的 `z∈[0,1]` 深度约定。

&nbsp;

**$y$ 翻转**

项目中使用如下方式进行 $y$ 翻转：

```c++
glm::mat4 projFlipY = proj;
projFlipY[1][1] *= -1.0f;
```

这并非唯一方案，以下两种方案同样能解决问题：

- 负视口高度

  Vulkan 允许 `VkViewport.height` 为负值（需 `VK_KHR_maintenance1` 扩展支持），表示“y 向下翻转的视口”。此时 CPU 侧矩阵保持 OpenGL 习惯不变，y 翻转由视口变换阶段吸收。

- 着色器翻转

  直接在顶点着色器最后一行 `gl_Position.y = -gl_Position.y;`。

&nbsp;

# 3. Vulkan 初始化

## 1. Instance

`VkInstance` 是 Vulkan 初始化流程的起点。与传统图形 API 不同，它并非全局单例。可以在同一进程内创建多个独立的 `VkInstance`，它们互不干扰。

创建 `VkInstance` 需要填充 `VkInstanceCreateInfo`：

```c++
typedef struct VkInstanceCreateInfo {
    VkStructureType          sType;
    const void*              pNext;
    VkInstanceCreateFlags    flags;
    const VkApplicationInfo* pApplicationInfo;
    uint32_t                 enabledLayerCount;
    const char* const*       ppEnabledLayerNames;
    uint32_t                 enabledExtensionCount;
    const char* const*       ppEnabledExtensionNames;
} VkInstanceCreateInfo;
```

&nbsp;

**Layer**

Vulkan 的 Loader 在应用与驱动（ICD）之间维护了一条调用链。层（Layer）就是被动态加载并插入这条链中的共享库，能够拦截、检查甚至修改流经的 Vulkan 函数调用。

需要显式启用的层如 Validation，用于 API 捕获/追踪、扩展实现；

默认自动启用的层如 Overlay，用于后处理、录屏、物理设备重排序。

>`VK_LAYER_KHRONOS_validation` 是 Khronos 官方提供的标准验证层。启用它能获得全面的参数校验、对象生命周期检查、线程安全检查等能力，帮助避免 API 误用。它的开销只存在于开发调试阶段，发布版本中禁用即可，不会影响最终性能。

&nbsp;

**Extension**

扩展（Extension）是在核心规范之外增加新功能的机制。它可以定义全新的命令、结构体、枚举值，也可以修改某些既有行为。

按照作用域可分为实例拓展和设备拓展：

- 实例拓展绑定整个 `VkInstance`，如 `VK_KHR_surface`，`VK_EXT_debug_utils`。
- 设备拓展绑定单个 `VkDevice`，如 `VK_KHR_swapchain`，特定硬件特性扩展。

扩展名称的前缀通常指示其来源与成熟度。如`KHR`由 Khronos 主导，通常具有跨厂商的广泛支持。而 `EXT` 代表多厂商协作，但不一定进入核心。厂商前缀如 `AMD`、`NV` 是特定厂商的硬件或驱动特性。

&nbsp;

|          |                          层 (Layer)                          |                       扩展 (Extension)                       |
| -------- | :----------------------------------------------------------: | :----------------------------------------------------------: |
| 本质     |          拦截器 / 中间件，是位于应用和驱动之间的库           |              功能模块，是 Vulkan API 规范的延伸              |
| 作用     | 改变 API 调用的执行过程（检查、记录、修改），不能增加新的 API 命令 |   增加新的 API 命令、结构体、枚举，扩展 Vulkan 能做的事情    |
| 提供者   |     通常由第三方（如 LunarG、GPU 厂商）提供，独立于驱动      |          通常由驱动（ICD）实现，代表硬件或平台能力           |
| 启用时机 | 实例层在 `vkCreateInstance` 启用，设备层/全局层参与后续设备链的构建 | 实例扩展在 `vkCreateInstance` 启用，设备扩展在 `vkCreateDevice` 启用 |

&nbsp;

**pNext**

`pNext` 是 Vulkan API 中一个核心的可扩展性机制，它的本质是一个指向单向链表的指针。在创建实例时，可将多个来自扩展的结构体串联起来，从而传递标准结构体字段无法覆盖的额外信息。

`pNext` 约定，所有可链入 `pNext` 链的 Vulkan 结构体，其前两个成员的类型和顺序都是固定的：

1. `VkStructureType sType`

   一个枚举值，用于标识这个结构体是什么类型。如 `VK_STRUCTURE_TYPE_VALIDATION_FEATURES_EXT`

2. `const void*`（或 `void*`）

   指针，用于指向链中的下一个结构体

这条链可以不断链接，任意长度。

对于 instance 创建而言，`pNext` 链主要用于传递实例级别的扩展配置，如 `VkDebugUtilsMessengerCreateInfoEXT` 或 `VkDebugReportCallbackCreateInfoEXT`，用于捕获实例创建和销毁期间产生的调试信息。`VkDirectDriverLoadingListLUNARG`，允许应用指定额外的驱动加载路径。

通过 `pNext` 链入的拓展，必须同时被添加到 `ppEnabledExtensionNames` 数组中。

&nbsp;

## 2. 使用校验

上文已经简单介绍 `VK_LAYER_KHRONOS_validation` 验证层。

但验证层只负责检查，拦截调用、发现问题并产生消息，消息本身不会自动送到任何地方，必须启用调试扩展、注册回调，应用才能收到它们。

完整的启用链路是：检查层是否可用 → 启用层与 `VK_EXT_debug_utils` 扩展 → 注册调试回调 → 创建 Messenger。

&nbsp;

**检查层可用性**

Vulkan 的惯例是两段式查询：先取数量，再取数据。`vkEnumerateInstanceLayerProperties` 枚举本机已安装的层：

```c++
std::uint32_t count = 0;
vkEnumerateInstanceLayerProperties(&count, nullptr);
std::vector<VkLayerProperties> layers(count);
vkEnumerateInstanceLayerProperties(&count, layers.data());
```

遍历比对层名，确认 `VK_LAYER_KHRONOS_validation` 是否存在。验证层只存在于开发环境，如不存在则降级为无校验运行。

&nbsp;

**启用层与扩展**

将层名填入 `VkInstanceCreateInfo` 的 `ppEnabledLayerNames`；同时必须启用 `VK_EXT_debug_utils` 实例扩展，调试回调属于该扩展的能力，只开层不开扩展无法收到消息。链入 `pNext` 的扩展必须同时出现在 `ppEnabledExtensionNames` 中：

```c++
enabledLayers.push_back("VK_LAYER_KHRONOS_validation");
enabledExtensions.push_back(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
```

&nbsp;

**回调与 Messenger**

接收消息的载体是 `VkDebugUtilsMessengerCreateInfoEXT`：`messageSeverity` 与 `messageType` 是过滤掩码，决定哪些消息进入回调；`pfnUserCallback` 指向回调函数；`pUserData` 会原样传回，通常用来取回 `this`：

```c++
VkDebugUtilsMessengerCreateInfoEXT debugInfo{};
debugInfo.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT;
debugInfo.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT
	| VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
debugInfo.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT
	| VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT
	| VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT;
debugInfo.pfnUserCallback = &Instance::handleDebugMessage;
debugInfo.pUserData = this;
```

- `messageSeverity`：VERBOSE / INFO / WARNING / ERROR 四级
- `messageType`：GENERAL（杂项）/ VALIDATION（违反规范）/ PERFORMANCE（性能警告）

该结构有两种使用方式，覆盖的时间窗不同：

1. 链入 `VkInstanceCreateInfo::pNext`：覆盖实例创建与销毁期间的消息——这个阶段 Messenger 尚不存在，`pNext` 是唯一的接收通道；

2. 实例创建成功后调用 `vkCreateDebugUtilsMessengerEXT` 创建正式的 Messenger：覆盖实例的整个生命周期。

>`vkCreateDebugUtilsMessengerEXT` 是扩展命令，不在核心函数表中，必须通过 `vkGetInstanceProcAddr` 动态加载。加载失败或创建失败时消息仍会输出到 stderr（验证层自身的默认行为），只是应用侧回调收不到。

```c++
const auto createMessenger = reinterpret_cast<PFN_vkCreateDebugUtilsMessengerEXT>(
	vkGetInstanceProcAddr(m_instance, "vkCreateDebugUtilsMessengerEXT"));
createMessenger(m_instance, &debugInfo, nullptr, &m_debugMessenger);
```

&nbsp;

**回调实现**

回调签名由扩展规定，调用约定必须是 `VKAPI_ATTR` / `VKAPI_CALL`。典型实现按严重级别分发到日志系统，并维护错误与警告的计数：

```c++
VkBool32 VKAPI_CALL handleDebugMessage(
	VkDebugUtilsMessageSeverityFlagBitsEXT severity,
	VkDebugUtilsMessageTypeFlagsEXT type,
	const VkDebugUtilsMessengerCallbackDataEXT* data, void* userData)；
```

- 返回值：`VK_FALSE` 表示只记录、不干预；返回 `VK_TRUE` 会以错误码中断本次 API 调用，仅用于想在特定违规处立即停下的调试场景。

- 计数器使用 `std::atomic`：回调可能被多个线程同时触发。

- `pUserData` 传回 `Instance*`，供回调更新计数与读取日志上下文。

上层模块在退出前汇总这两个计数，即可确认整个初始化流程没有触发验证错误。demo4 的用法：

```c++
VWZ_LOG_INFO("校验层消息: {} 条错误 / {} 条警告", instance.errorCount(), instance.warningCount());
```

&nbsp;

**销毁**

`vkDestroyDebugUtilsMessengerEXT` 同样需要通过 `vkGetInstanceProcAddr` 动态加载，且必须先于 `vkDestroyInstance` 调用，Messenger 是实例的派生对象，实例销毁后其函数指针也随之失效：先销毁 Messenger，再销毁 Instance。

&nbsp;

# 4. 设备与表面

## 1. surface

Vulkan 的核心规范是平台无关的，它没有窗口的概念。一个只依赖 Vulkan 核心 API 的应用可以把图像渲染到内存里，但无法把它显示到屏幕上。

而与窗口系统的对接由一组统称 WSI（Window System Integration）的扩展完成。

&nbsp;

**两层设计**

WSI 采用“平台无关 + 平台相关”两层结构：

- `VK_KHR_surface`（实例扩展）：定义抽象的 `VkSurfaceKHR` 句柄以及后续呈现流程要用到的通用语义。它不对应任何真实窗口，而是可以呈现图像的目标。

- 平台扩展：为具体窗口系统提供 surface 的创建函数，如 `VK_KHR_win32_surface`、`VK_KHR_xcb_surface`、`VK_KHR_wayland_surface`、`VK_KHR_android_surface` 等。

这样拆分的收益是：surface 创建之后的全部流程（查询呈现支持、创建交换链、呈现图像）都只面向 `VkSurfaceKHR`，平台差异被压缩到创建这一处。实例创建时必须把两层的扩展名一并写入 `ppEnabledExtensionNames`，加载器要据此决定把哪些实现接进调用链，事后无法追加。

项目在 Windows 上的做法（`InstanceConfig::enableSurfaceExtensions` 默认为 true）：

```c++
if (config.enableSurfaceExtensions) 
{
	enabledExtensions.push_back(VK_KHR_SURFACE_EXTENSION_NAME);      
	enabledExtensions.push_back(VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
}
```

&nbsp;

**创建 Surface**

以 Windows 为例，`vkCreateWin32SurfaceKHR` 需要窗口句柄与模块实例句柄：

```c++
VkWin32SurfaceCreateInfoKHR surfaceInfo{};
surfaceInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
surfaceInfo.hinstance = hInstance;  // 模块句柄
surfaceInfo.hwnd = hwnd;            // 窗口句柄

VkSurfaceKHR surface = VK_NULL_HANDLE;
vkCreateWin32SurfaceKHR(instance, &surfaceInfo, nullptr, &surface);
```

`hwnd` 来自应用自己的窗口系统，项目中 `window->nativeWindow().window` 。Vulkan 不会自动创建窗口，也不会与窗口系统建立隐式关联，surface 必须由应用显式创建。

&nbsp;

**与队列族的关系**

surface 建好只代表有地方可以呈现，不代表任何队列都能往它上面呈现。设备初始化时需要检查每个队列族的呈现能力，通用查询是：

```c++
VkBool32 supported = VK_FALSE;
vkGetPhysicalDeviceSurfaceSupportKHR(physicalDevice, queueFamilyIndex, surface, &supported);
```

输出参数 `supported` 为 `VK_TRUE` 的队列族才能向这个 surface 呈现。这个查询针对具体的 surface，与平台无关。`VK_KHR_win32_surface` 另外提供了 `vkGetPhysicalDeviceWin32PresentationSupportKHR`，只按队列族回答能否向 Win32 窗口呈现，不针对具体的 surface；项目统一使用前者。选择物理设备与队列族时必须把“支持图形 + 支持呈现”作为条件。

&nbsp;

**创建时机与依赖关系**

`vkCreateWin32SurfaceKHR` 只用到 instance、窗口句柄与模块句柄，不需要物理设备。反过来，选择物理设备时要用 surface 判断各队列族能否呈现。所以顺序只能是先创建 surface，再选择物理设备，demo5 的流程是 instance → 窗口 → surface → 枚举物理设备 → 选择：

```c++
zvk::Surface surface;
if (!surface.create(instance.handle(), static_cast<HWND>(native.window), static_cast<HINSTANCE>(native.instance)))
{
	return;
}

const std::vector<zvk::PhysicalDeviceInfo> devices = zvk::enumeratePhysicalDevices(instance.handle());
zvk::DeviceSelection selection;
if (!zvk::selectPhysicalDevice(surface.handle(), devices, selection))
{
	return;
}
```

surface 属于 instance，创建时以 instance 为参数，销毁时同样需要，所以必须先于 instance 销毁。

&nbsp;

**表面能力**

选定物理设备之后，用 `vkGetPhysicalDeviceSurfaceCapabilitiesKHR` 查询这块设备向这个 surface 呈现时的限制：

```c++
VkSurfaceCapabilitiesKHR capabilities{};
vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &capabilities);
```

demo5 打印了其中与交换链关系最直接的三项：

- `minImageCount` / `maxImageCount`：交换链图像数量的下限与上限，`maxImageCount` 为 0 表示不设上限。
- `currentExtent`：交换链图像应当采用的尺寸，由窗口决定；取特殊值 `0xFFFFFFFF` 时表示由应用在 `minImageExtent` 与 `maxImageExtent` 之间自行决定。
- `minImageExtent` / `maxImageExtent`：允许的尺寸范围。

项目把尺寸的文字描述封装在 `extentText` 中，两种情形分别输出：

```c++
std::string zvk::extentText(const VkSurfaceCapabilitiesKHR& capabilities)
{
	if (capabilities.currentExtent.width == 0xFFFFFFFFu)
	{
		return "decided by the application within min..max";
	}
	return std::format("{}x{}(decided by the surface)", capabilities.currentExtent.width, capabilities.currentExtent.height);
}
```

&nbsp;

**表面格式**

`vkGetPhysicalDeviceSurfaceFormatsKHR` 返回这块设备向这个 surface 支持的格式列表。每一项是 `VkFormat` 与 `VkColorSpaceKHR` 的组合：前者描述每个通道的位宽与编码方式（`UNORM` 还是 `SRGB`），后者描述像素值如何解释成颜色（`SRGB_NONLINEAR_KHR` 即标准的 sRGB）。

```c++
std::uint32_t count = 0;
vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, nullptr);
std::vector<VkSurfaceFormatKHR> formats(count);
vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &count, formats.data());
```

> 如果列表只有一项且 `format` 为 `VK_FORMAT_UNDEFINED`，这是通配，表示设备不限制格式，由应用自行决定。选择时通常优先 `VK_FORMAT_B8G8R8A8_SRGB` 配 `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`，没有则取列表第一项。

&nbsp;

**呈现模式**

屏幕按固定频率逐行刷新，常见为每秒 60 次。每两次刷新之间有一小段垂直消隐期（VBLANK），此时显示器不读取新内容。

垂直同步（V-Sync）指呈现引擎只在垂直消隐期切换要显示的图像，帧率被显示器的刷新率对齐，画面不会撕裂，代价是提交方可能被阻塞，帧率只能落在刷新率的整数分之一上（60、30、15）。如果不等垂直消隐期就切换图像，屏幕上半部分与下半部分可能来自两帧，出现错位、撕裂。

`vkGetPhysicalDeviceSurfacePresentModesKHR` 返回设备支持的呈现模式，它决定图像何时被送到屏幕，以及是否与垂直同步绑定：

- `VK_PRESENT_MODE_IMMEDIATE_KHR`：立即提交，不等垂直同步，可能出现撕裂。
- `VK_PRESENT_MODE_MAILBOX_KHR`：垂直消隐期呈现队列中最新的一帧，丢弃过时的，不撕裂且延迟低。
- `VK_PRESENT_MODE_FIFO_KHR`：在垂直消隐期按顺序呈现，队列满时阻塞提交方，即通常所说的垂直同步。
- `VK_PRESENT_MODE_FIFO_RELAXED_KHR`：与 FIFO 相同，但队列为空时不等垂直消隐期，可能撕裂。

> `VK_PRESENT_MODE_FIFO_KHR` 是规范唯一保证必须支持的模式，其余模式因设备而异，查询到之后才能使用。

&nbsp;

**查询的共同点**

三组查询的参数都是“物理设备 + surface”：同一块显卡接不同的 surface，或者同一个 surface 换一块显卡，结果都可能不同。所以它们都必须在选定物理设备之后进行。此外 `currentExtent` 跟随窗口尺寸变化，窗口大小改变后需要重新查询。

`Surface` 类把这些调用封装为成员函数，demo5 中的对应关系：

- `vkCreateWin32SurfaceKHR` → `create`
- `vkGetPhysicalDeviceSurfaceSupportKHR` → `supportsPresentation`
- `vkGetPhysicalDeviceSurfaceCapabilitiesKHR` → `queryCapabilities`
- `vkGetPhysicalDeviceSurfaceFormatsKHR` → `queryFormats`
- `vkGetPhysicalDeviceSurfacePresentModesKHR` → `queryPresentModes`
- `vkDestroySurfaceKHR` → `destroy`

&nbsp;

## 2. 队列和队列族

应用不直接驱动 GPU。所有工作先录进命令缓冲，再交给队列，由队列送往硬件执行。

&nbsp;

**队列**

`VkQueue` 是逻辑设备的对象，代表 GPU 上的一个执行通道。命令缓冲提交给队列之后才开始执行，呈现图像（`vkQueuePresentKHR`）同样经由队列。

同一个队列内的命令缓冲按提交顺序执行。不同队列之间没有任何隐式的先后关系，要让一个队列的工作等待另一个队列完成，必须显式同步。

&nbsp;

**队列族**

GPU 内部并不只有一个执行单元，三维渲染、通用计算、数据拷贝可能各有独立的硬件，能力各不相同。Vulkan 不让应用直接指定用哪个硬件，而是把设备的队列划分为若干队列族：同一族内的队列能力完全相同，能力用一组标志位描述。

```c++
std::uint32_t familyCount = 0;
vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, nullptr);
std::vector<VkQueueFamilyProperties> families(familyCount);
vkGetPhysicalDeviceQueueFamilyProperties(physicalDevice, &familyCount, families.data());
```

与枚举扩展一样采用两段式调用。每一项 `VkQueueFamilyProperties` 中，选卡时最关心两个成员：

- `queueFlags`：这一族的能力，是若干标志位的组合。
- `queueCount`：这一族里有几个队列，即创建逻辑设备时最多能从这个族里取几个。

与渲染相关的三个标志位：

- `VK_QUEUE_GRAPHICS_BIT`：支持图形操作，即绘制图元、执行图形管线。
- `VK_QUEUE_COMPUTE_BIT`：支持计算操作，即分发计算着色器。
- `VK_QUEUE_TRANSFER_BIT`：支持传输操作，即缓冲与图像之间的拷贝。

> 规范规定：凡是支持图形或计算操作的队列，一定也允许执行传输操作。因此一个族即使没有单独报告 `VK_QUEUE_TRANSFER_BIT`，图形和计算队列照样可以做拷贝。

呈现能力不在 `queueFlags` 里。它取决于队列族与 surface 的组合，只能用上一节的 `vkGetPhysicalDeviceSurfaceSupportKHR` 逐个查询。所以图形族与呈现族是两个独立的条件，它们可以是同一个族，也可以不是。

&nbsp;

**队列族确定**

`selectPhysicalDevice` 对每块候选设备找出三个队列族的下标，记在 `DeviceSelection` 中：

- 图形族：第一个带 `VK_QUEUE_GRAPHICS_BIT` 的族。找不到就淘汰这块设备。
- 呈现族：第一个能向目标 surface 呈现的族。找不到同样淘汰。
- 传输族：优先选只带 `VK_QUEUE_TRANSFER_BIT`、不带图形和计算位的专用传输族；没有就退回图形族。

```c++
std::uint32_t transferFamily = graphicsFamily;
for (std::uint32_t f = 0; f < info.queueFamilies.size(); ++f)
{
	const VkQueueFlags flags = info.queueFamilies[f].queueFlags;
	if ((flags & VK_QUEUE_TRANSFER_BIT) != 0 && (flags & (VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT)) == 0)
	{
		transferFamily = f;
		break;
	}
}
```

&nbsp;

**创建队列**

队列不能单独创建。创建逻辑设备时用一组 `VkDeviceQueueCreateInfo` 说明在哪些族里各建几个队列，设备建好之后队列数量就不能再变。队列也不能单独销毁，随逻辑设备一起销毁。

```c++
const float queuePriority = 1.0f;
std::vector<std::uint32_t> families{ selection.graphicsFamily };
if (selection.presentFamily != selection.graphicsFamily)
{
	families.push_back(selection.presentFamily);
}

std::vector<VkDeviceQueueCreateInfo> queueCreateInfos;
for (const std::uint32_t family : families)
{
	VkDeviceQueueCreateInfo queueInfo{};
	queueInfo.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
	queueInfo.queueFamilyIndex = family;
	queueInfo.queueCount = 1;
	queueInfo.pQueuePriorities = &queuePriority;
	queueCreateInfos.push_back(queueInfo);
}
```

- `queueFamilyIndex`：队列族的下标，即查询结果数组中的下标。
- `queueCount`：在这个族里创建几个队列，不能超过该族的 `queueCount`。
- `pQueuePriorities`：每个队列一个 0.0 到 1.0 的值，表示提交到该队列的工作的优先级。

项目对下标去重后每个族只建 1 个队列：图形族与呈现族相同时只有一个条目，不同时才有两个。传输族的判断与此同理，代码中省略。

设备创建后用 `vkGetDeviceQueue` 按族下标和族内下标取回队列：

```c++
vkGetDeviceQueue(m_device, selection.graphicsFamily, 0, &m_graphicsQueue);
if (selection.presentFamily == selection.graphicsFamily)
{
	m_presentQueue = m_graphicsQueue;
}
else
{
	vkGetDeviceQueue(m_device, selection.presentFamily, 0, &m_presentQueue);
}
```

两个族相同时取回的是同一个队列，直接复用句柄即可。`Device` 把它们保存为 `graphicsQueue()`、`presentQueue()`、`transferQueue()`，demo5 创建设备后打印的就是前两个。

&nbsp;

## 3. device

`VkDevice` 是逻辑设备，是到某块物理设备的一个连接。

物理设备句柄只能用来查询，不能在上面创建资源；缓冲、图像、管线，包括队列，都属于某个逻辑设备。同一块物理设备可以创建多个逻辑设备，彼此独立。

`vkCreateDevice` 决定要哪些队列、启用哪些设备扩展、启用哪些特性。三者都写在 `VkDeviceCreateInfo` 中：

```c++
typedef struct VkDeviceCreateInfo {
    VkStructureType                    sType;
    const void*                        pNext;
    VkDeviceCreateFlags                flags;
    uint32_t                           queueCreateInfoCount;
    const VkDeviceQueueCreateInfo*     pQueueCreateInfos;
    uint32_t                           enabledLayerCount;
    const char* const*                 ppEnabledLayerNames;
    uint32_t                           enabledExtensionCount;
    const char* const*                 ppEnabledExtensionNames;
    const VkPhysicalDeviceFeatures*    pEnabledFeatures;
} VkDeviceCreateInfo;
```

- `pQueueCreateInfos`：要创建的队列。
- `pNext`：要启用的特性，是一个结构体链。
- `ppEnabledExtensionNames`：要启用的设备扩展。
- `pEnabledFeatures`：Vulkan 1.0 的启用方式，只覆盖核心特性，已被 `pNext` 取代。
- `enabledLayerCount` / `ppEnabledLayerNames`：遗留字段，为 0 和 `NULL`。device 层的 Layer 早已废弃，校验层是在实例上启用的。

> 请求的扩展或特性只要有一项设备不支持，`vkCreateDevice` 就返回 `VK_ERROR_EXTENSION_NOT_PRESENT` 或 `VK_ERROR_FEATURE_NOT_PRESENT`。所以两者都要先查询再启用。

&nbsp;

**设备扩展**

实例扩展随实例启用，设备扩展则针对具体的物理设备，是否可用要按设备查询。`VK_KHR_swapchain` 是其中最基本的一个，交换链把渲染结果送到 surface，能否支持取决于显卡。

```c++
std::uint32_t count = 0;
vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, nullptr);
std::vector<VkExtensionProperties> extensions(count);
vkEnumerateDeviceExtensionProperties(physicalDevice, nullptr, &count, extensions.data());
```

第二个参数是 Layer 名，已经没有意义，传 `nullptr`。项目把它封装成 `enumerateDeviceExtensions`，创建设备前把 `requestedExtensions` 中的每一项与查询结果比对，缺少任何一个就中止创建，并给出比错误码更明确的原因。

&nbsp;

**特性**

特性是硬件可选的功能，例如几何着色器、各向异性过滤、时间线信号量，有的设备有，有的没有。它与扩展的区别在于：扩展带来新的命令和结构体，特性是已有命令上的一个开关。

- 要使用某个特性，必须在创建逻辑设备时显式启用，设备建好之后不能再改。
- 没启用的特性不能使用，否则是无效用法。
- 有的特性有运行时代价，不要把支持的特性全部打开，用到哪个开哪个。

查询与启用用的是同一套结构体，这是 `pNext` 链的典型用法：

- Vulkan 1.0 的核心特性都在 `VkPhysicalDeviceFeatures` 中，用 `vkGetPhysicalDeviceFeatures` 查询。
- 之后每个版本新增的特性各有一个结构体，例如 `VkPhysicalDeviceVulkan12Features`、`VkPhysicalDeviceVulkan13Features`。把它们链在 `VkPhysicalDeviceFeatures2` 的 `pNext` 上，用 `vkGetPhysicalDeviceFeatures2` 一次查完。
- 启用时把同样的链挂到 `VkDeviceCreateInfo::pNext`，成员填 `VK_TRUE` 即启用。此时 `pEnabledFeatures` 必须为 `NULL`，核心特性填在 `VkPhysicalDeviceFeatures2::features`。

以 `dynamicRendering` 为例，先查询：

```c++
VkPhysicalDeviceVulkan13Features available13{};
available13.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES;
VkPhysicalDeviceFeatures2 features2{};
features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
features2.pNext = &available13;
vkGetPhysicalDeviceFeatures2(physicalDevice, &features2);
```

查询返回的每个成员都表示该特性是否受支持。

&nbsp;

**必需与可选**

查询之后要决定：特性缺失时是中止还是降级。项目两种都有：

- `dynamicRendering` 是必需的，不支持就中止创建。后面的章节都依赖它，退回传统渲染过程等于写另一套代码。
- `samplerAnisotropy`、`descriptorIndexing`、`drawIndirectCount`、`timelineSemaphore` 是可选的，不支持就告警并跳过。

各特性的用途：

- `samplerAnisotropy`：采样器可以使用各向异性过滤，斜视角下的贴图更清晰。
- `descriptorIndexing`：描述符可以按运行时的索引访问，描述符数组的大小不定，是 bindless 的基础。它有一组依赖特性，必须按规范全部同时启用，项目按整组判断，缺一个就整组不启用。
- `drawIndirectCount`：间接绘制的次数可以由 GPU 写入的计数缓冲决定。
- `timelineSemaphore`：时间线信号量，用一个单调递增的计数值代替只能触发一次的二值信号量。

`VkPhysicalDeviceVulkan13Features` 是 Vulkan 1.3 的结构体，设备版本低于 1.3 时不认识它，`dynamicRendering` 要改用 `VK_KHR_dynamic_rendering` 扩展。设备的版本取自 `VkPhysicalDeviceProperties::apiVersion`，可能低于实例的版本，所以项目在查询特性之前先检查它，低于 1.3 就中止创建，不做扩展的兼容。

特性查询完毕后，按结果拼出启用链：

```c++
VkPhysicalDeviceFeatures2 features2{};
features2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
features2.features = enabledCore;
if (features12Enabled)
{
	features2.pNext = &features12;
}
if (config.enableDynamicRendering)
{
	if (features12Enabled)
	{
		features12.pNext = &features13;
	}
	else
	{
		features2.pNext = &features13;
	}
}
```

链的形状随结果变化：没有任何 1.2 特性可用时 `features12` 不入链，`features13` 直接接在 `features2` 后面。

&nbsp;

**创建设备**

```c++
VkDeviceCreateInfo createInfo{};
createInfo.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
createInfo.pNext = &features2;
createInfo.queueCreateInfoCount = static_cast<std::uint32_t>(queueCreateInfos.size());
createInfo.pQueueCreateInfos = queueCreateInfos.data();
createInfo.enabledExtensionCount = static_cast<std::uint32_t>(requestedExtensions.size());
createInfo.ppEnabledExtensionNames = requestedExtensions.data();

const VkResult createResult = vkCreateDevice(physicalDevice, &createInfo, nullptr, &m_device);
```

> `pQueueCreateInfos` 中同一个队列族只能出现一次。图形族、呈现族、传输族有重复时要合并成一个条目

创建成功后用 `vkGetDeviceQueue` 取回队列。`Device` 保存设备句柄和三个队列，对外提供 `handle()`、`graphicsQueue()`、`presentQueue()`、`transferQueue()`，与 `Instance`、`Surface` 一样不可拷贝、不可移动。

&nbsp;

**销毁**

用设备创建的对象（交换链、缓冲、管线等）必须先于设备销毁，否则违反有效用法，且资源生命周期不可依赖。队列随设备一起销毁。

`vkDeviceWaitIdle` 等价于对设备上的每个队列调用 `vkQueueWaitIdle`，阻塞到所有已提交的工作执行完毕。销毁对象之前先等设备闲置，保证 GPU 不再使用即将销毁的资源。

&nbsp;

# 5. 命令与缓冲

## 1. command

在 Vulkan 中，应用不直接调用 GPU。需要先录进命令缓冲（`VkCommandBuffer`），再提交给队列。

录制是 CPU 把命令写进一块内存，此时 GPU 并未做事，提交之后才开始执行。

命令缓冲不能单独创建，只能从命令池里分配。

&nbsp;

**命令池**

`VkCommandPool` 是命令缓冲的来源，负责它们的分配和回收。池属于某个逻辑设备，并且绑定一个队列族，从池里分配的命令缓冲只能提交给这个族的队列。

```c++
VkCommandPoolCreateInfo createInfo{};
createInfo.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
createInfo.flags = flags;
createInfo.queueFamilyIndex = queueFamily;

const VkResult result = vkCreateCommandPool(device, &createInfo, nullptr, &m_pool);
```

- `queueFamilyIndex`：队列族下标。demo6 用图形族，因为提交的目标是 `graphicsQueue()`。
- `flags`：两个标志，默认都不设。
  - `VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT`：允许单独重置某个命令缓冲，包括重新开始录制时的隐式重置。不设的话只能用 `vkResetCommandPool` 整池重置。
  - `VK_COMMAND_POOL_CREATE_TRANSIENT_BIT`：声明池里的命令缓冲生命周期都较短，驱动可以据此选择内存分配策略。

> 命令池需要外部同步：同一时刻只能有一个线程操作一个池。多线程录制时每个线程各建一个池，这也是命令池存在的主要理由。

池销毁时，从它分配的命令缓冲全部释放，不需要逐个处理；但它们不能还在执行中。

&nbsp;

**分配命令缓冲**

```c++
VkCommandBufferAllocateInfo allocInfo{};
allocInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
allocInfo.commandPool = m_pool;
allocInfo.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
allocInfo.commandBufferCount = count;

std::vector<VkCommandBuffer> buffers(count, VK_NULL_HANDLE);
const VkResult result = vkAllocateCommandBuffers(m_device, &allocInfo, buffers.data());
```

- `level`：`PRIMARY` 可以直接提交给队列；`SECONDARY` 不能单独提交，只能被主命令缓冲执行（`vkCmdExecuteCommands`）。
- `commandBufferCount`：一次分配几个。批量分配只要有一个失败，全部回滚并置空句柄，不会出现只分配了一半的状态。

刚分配的命令缓冲处于初始状态。不用时用 `vkFreeCommandBuffers` 释放，或者等池销毁时一起回收。

&nbsp;

**命令缓冲的状态**

一个命令缓冲在任一时刻只处于一种状态：

- 初始（initial）：刚分配或刚重置，里面没有内容。
- 录制中（recording）：`vkBeginCommandBuffer` 之后，可以往里录命令。
- 可执行（executable）：`vkEndCommandBuffer` 之后，随时可以提交。
- 待处理（pending）：已经提交，GPU 正在执行或等待执行。这期间不能动它。
- 无效（invalid）：被释放，或者所属的池被重置或销毁。

执行完成后命令缓冲回到可执行状态，可以原样再提交一次；要改内容就得先重置，回到初始状态。

> 池没有设 `RESET_COMMAND_BUFFER` 位时，命令缓冲必须处于初始状态才能开始录制。设了之后，开始录制会顺带重置，可执行状态的缓冲可以直接重录。项目默认设这个位。

&nbsp;

**开始录制**

```c++
VkCommandBufferBeginInfo beginInfo{};
beginInfo.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
beginInfo.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;

result = vkBeginCommandBuffer(cmd, &beginInfo);
```

`flags` 说明这块命令缓冲将如何被使用，驱动据此做优化：

- `VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT`：每次录制只提交一次，之后必须重置才能再用。
- `VK_COMMAND_BUFFER_USAGE_SIMULTANEOUS_USE_BIT`：处于待处理状态时也允许再次提交。与上一项互斥。
- `VK_COMMAND_BUFFER_USAGE_RENDER_PASS_CONTINUE_BIT`：用于次级命令缓冲，说明它整个位于渲染过程内部。

&nbsp;

**录制命令**

录制就是把命令依次写进命令缓冲。所有录制命令都以 `vkCmd` 开头，没有返回值，因为它们并不执行，只是记录。录制期间发现的错误推迟到 `vkEndCommandBuffer` 的返回值报告，所以结束录制必须检查返回值。

demo6 只录了一条：

```c++
vkCmdFillBuffer(cmd, buffer.handle(), 0, VK_WHOLE_SIZE, kPattern);
```

让 GPU 用一个固定的值填满整块 buffer。

> 两种 buffer 不是一回事。命令缓冲（`VkCommandBuffer`）承载的是命令；这里的 buffer（`VkBuffer`）承载的是数据，是命令的操作对象。

同一个命令缓冲里的命令按录制顺序执行。

命令的参数在录制时就写进命令缓冲，之后修改局部变量不影响已录好的命令。但命令引用的资源必须活到执行结束，不能录完就销毁。

&nbsp;

**提交**

```c++
VkSubmitInfo submitInfo{};
submitInfo.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
submitInfo.commandBufferCount = 1;
submitInfo.pCommandBuffers = &cmd;

result = vkQueueSubmit(queue, 1, &submitInfo, fence);
```

- `pCommandBuffers`：要提交的命令缓冲数组，按数组顺序执行。
- `fence`：本次提交的完成信号，下面讲。

`vkQueueSubmit` 立即返回，CPU 继续往下走，GPU 在后台执行。

> 提交的队列必须属于命令池所在的队列族，否则是无效用法。

&nbsp;

**围栏**

围栏（`VkFence`）是一次提交的完成信号。创建时不带标志，处于未触发状态；随 `vkQueueSubmit` 交出去之后，队列执行完这次提交的所有命令缓冲时触发。

```c++
VkFenceCreateInfo fenceInfo{};
fenceInfo.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
vkCreateFence(device, &fenceInfo, nullptr, &fence);

vkWaitForFences(device, 1, &fence, VK_TRUE, UINT64_MAX);
```

`vkWaitForFences` 阻塞到围栏触发，最后一个参数是超时时间，`UINT64_MAX` 表示一直等。

等待不是可选项，GPU 还在用的命令缓冲和资源都不能释放或修改。围栏只能让 CPU 等待，粒度是整次提交。GPU 内部两项工作之间的先后（队列与队列之间、绘制与拷贝之间）用信号量和屏障。围栏可以重复使用，再次提交前先用 `vkResetFences` 复位。

&nbsp;

**一次提交**

`oneTimeSubmit` 把上面这套流程封装成一个函数：建围栏、分配、录制、提交、等待、释放，调用方只需要提供录制的内容。

```c++
const bool submitted = zvk::oneTimeSubmit(device.handle(), queue, pool,
[&buffer](VkCommandBuffer cmd) 
{
	vkCmdFillBuffer(cmd, buffer.handle(), 0, VK_WHOLE_SIZE, kPattern);
});
```

返回时 GPU 的工作已经完成，可以放心读结果。它每次都阻塞 CPU，并且每次新建围栏、重新分配命令缓冲，所以只适合初始化阶段的少量工作，比如往显存上传数据，不适合放进每帧。

&nbsp;

**验证 GPU 执行**

demo6 的流程：

- CPU 先把缓冲映射到内存，全部清零。
- `oneTimeSubmit` 让 GPU 用 `0xABABABAB` 填充它。
- 围栏触发后 CPU 再读回来，逐字比对。

读回的每个字都等于填充值，说明命令确实被 GPU 执行过。这是第一个由 GPU 完成实际工作的程序。

&nbsp;

## 2. buffer

`VkBuffer` 是一块给 GPU 用的存储区域，以字节为单位，按偏移访问。可以视作一个不限定元素类型的字节数组，渲染中的顶点数据、索引数据、着色器参数等都可存放在其中。

&nbsp;

**创建缓冲**

```c++
VkBufferCreateInfo bufferInfo{};
bufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
bufferInfo.size = size;
bufferInfo.usage = usage;
bufferInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

const VkResult result = vkCreateBuffer(device, &bufferInfo, nullptr, &m_buffer);
```

- `size`：字节数，必须大于 0。
- `usage`：声明缓冲的用途，比如 `VK_BUFFER_USAGE_TRANSFER_SRC_BIT`（拷贝的源）、`VK_BUFFER_USAGE_TRANSFER_DST_BIT`（拷贝或填充的目标）。不能为 0。之后用到缓冲的每条命令都要求对应的标志，如`vkCmdFillBuffer` 要求目标缓冲带 `TRANSFER_DST`，缺少时校验层报错。
- `sharingMode`：`EXCLUSIVE` 表示同一时刻只被一个队列族使用；`CONCURRENT` 表示多个队列族同时使用，需要列出这些队列族。

这一步只得到一个句柄，还没有任何存储。

&nbsp;

**内存需求**

```c++
VkMemoryRequirements requirements{};
vkGetBufferMemoryRequirements(device, m_buffer, &requirements);
```

- `size`：这块缓冲实际需要的内存大小，可能大于创建时指定的 `size`，所以分配时用它。
- `alignment`：缓冲在内存对象中的偏移必须满足的对齐。
- `memoryTypeBits`：每一位对应一种内存类型，置位表示这种内存可以用于这个缓冲。

&nbsp;

**内存类型**

```c++
VkPhysicalDeviceMemoryProperties memProps{};
vkGetPhysicalDeviceMemoryProperties(physicalDevice, &memProps);
```

物理设备的内存分成若干堆（`memoryHeaps`），每个堆里再分出若干类型（`memoryTypes`）。堆是物理存储，比如显存或系统内存；类型是带属性的访问方式，用 `propertyFlags` 描述。和用途相关的几位：

- `VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT`：GPU 访问最快。
- `VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT`：可以被 CPU 映射和读写。
- `VK_MEMORY_PROPERTY_HOST_COHERENT_BIT`：CPU 和 GPU 看到的是同一份数据，不需要手动刷新或失效缓存。
- `VK_MEMORY_PROPERTY_HOST_CACHED_BIT`：CPU 一侧有缓存，CPU 读取较快。

选内存类型要同时满足两个条件：缓冲支持它，并且它带有全部需要的属性。

```c++
const bool allowed = (typeFilter & (1u << i)) != 0;
const bool satisfied = (memProps.memoryTypes[i].propertyFlags & properties) == properties;
```

&nbsp;

**分配与绑定**

```c++
VkMemoryAllocateInfo allocInfo{};
allocInfo.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
allocInfo.allocationSize = requirements.size;
allocInfo.memoryTypeIndex = typeIndex;

vkAllocateMemory(device, &allocInfo, nullptr, &m_memory);
vkBindBufferMemory(device, m_buffer, m_memory, 0);
```

最后一个参数是缓冲在这块内存里的起始偏移。绑定之后缓冲才能使用，并且必须完整、连续地绑定到一块内存对象上。绑定只是建立关联，不移动数据。

&nbsp;

**映射**

```c++
vkMapMemory(m_device, m_memory, 0, m_size, 0, &m_mapped);
```

`vkMapMemory` 把内存对象映射到进程的地址空间，返回的指针可以直接读写，GPU 通过缓冲访问的就是这块存储。内存类型必须带 `HOST_VISIBLE`。

- 同一块内存不能重复映射，`vkUnmapMemory` 之后才能再次映射。
- 它不检查 GPU 是否正在使用这块内存。CPU 读写之前，应用要保证之前提交的相关命令已经执行完，demo6 靠围栏保证这一点。
- 没带 `HOST_COHERENT` 的内存，写入后要调 `vkFlushMappedMemoryRanges`，读取前要调 `vkInvalidateMappedMemoryRanges`。

`Buffer` 用 `m_mapped` 记录当前是否已映射，`destroy` 时先解除映射，再销毁缓冲、释放内存。

&nbsp;

**暂存缓冲**

demo6 把缓冲放在 CPU 可读写的内存里，是为了读回结果。实际使用时数据应放在 `DEVICE_LOCAL` 内存中，GPU 访问最快，但它在独立显卡上不能映射。所以 CPU 写好的数据要先放进一块可映射的暂存缓冲，再用一次拷贝命令传过去。`createWithStaging` 做的就是这件事：

- 建暂存缓冲：`TRANSFER_SRC`，`HOST_VISIBLE | HOST_COHERENT`，映射后 `memcpy` 写入数据。
- 建目标缓冲：`usage` 加上 `TRANSFER_DST`，`DEVICE_LOCAL`。
- 录制 `vkCmdCopyBuffer`，用 `oneTimeSubmit` 提交并等待完成。
- 暂存缓冲离开作用域，自动销毁。

```c++
const VkBufferCopy region{ 0, 0, size };
vkCmdCopyBuffer(cmd, staging.handle(), m_buffer, 1, &region);
```

`VkBufferCopy` 的三个字段是源偏移、目标偏移和字节数。

&nbsp;

**所有权**

`Buffer` 是资源对象，不可拷贝，可移动。移动时用 `std::exchange` 把句柄转走并清空源对象。缓冲和内存都属于逻辑设备，必须先于设备销毁。

&nbsp;

# 6. 交换链与呈现

在上文中，我们使用 command 已经能让 GPU 工作，但产物落回了 buffer 中。为了正确绘制到窗口中，还需要交换链和同步系统的配合。

首先需要明确，我们的绘制的最终目标是窗口像素。但窗口像素的所有权不属于应用，而是属于呈现引擎。应用只能从呈现引擎处获取图像，绘制完成之后将图像交回去显示。而应用和呈现引擎打交道的方式就是交换链。

>呈现引擎（Presentation Engine）是 Vulkan 规范对平台显示系统的叫法，指最终把像素送到屏幕上的那一方，在 Windows 上通常是桌面窗口管理器（DWM）。它不是 Vulkan 对象，没有句柄，应用只通过交换链和它打交道，`vkAcquireNextImageKHR` 从它那里取图像，`vkQueuePresentKHR` 把图像交回去显示。
>
>surface 抽象显示到哪个窗口，呈现引擎决定图像显示到这个窗口的方式和时机。

&nbsp;

## 1. SwapChain

交换链（`VkSwapchainKHR`）是一组和 surface 关联的图像。应用在其中一张图像上渲染，然后把它交给呈现引擎显示到窗口上。屏幕上某一时刻只显示一张，其余的可以排队等待。

交换链里的图像由平台创建，归呈现引擎所有，应用不需要为它们分配内存。这一点和 `VkBuffer` 不同。应用对一张图像的使用权从取到它开始，到交还为止，中间转换布局、录制渲染命令。

&nbsp;

**查询表面能力**

使用三个函数查询 surface 支持的内容用以决定交换链的参数。

```c++
VkSurfaceCapabilitiesKHR caps{};
vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physicalDevice, surface, &caps);

std::uint32_t formatCount = 0;
vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, nullptr);
std::vector<VkSurfaceFormatKHR> formats(formatCount);
vkGetPhysicalDeviceSurfaceFormatsKHR(physicalDevice, surface, &formatCount, formats.data());
```

格式列表和呈现模式列表都采用 Vulkan 常见的两段式查询：第一次取数量，第二次取内容。`vkGetPhysicalDeviceSurfacePresentModesKHR` 的用法相同。

`VkSurfaceCapabilitiesKHR` 里用到的成员：

- `minImageCount`、`maxImageCount`：交换链里图像数量的范围。`maxImageCount` 为 0 表示没有上限。
- `currentExtent`：surface 当前的像素尺寸。如果是 `(0xFFFFFFFF, 0xFFFFFFFF)`，表示由应用决定，这时要在 `minImageExtent` 和 `maxImageExtent` 之间选一个。
- `currentTransform`：surface 当前的旋转或翻转。
- `supportedCompositeAlpha`：窗口和其他窗口合成时支持的 alpha 处理方式。

`vkGetPhysicalDeviceSurfaceFormatsKHR` 返回格式和色彩空间的组合列表。如果列表里只有一项且格式是 `VK_FORMAT_UNDEFINED`，表示平台没有偏好，由应用指定。

`vkGetPhysicalDeviceSurfacePresentModesKHR` 返回支持的呈现模式，决定呈现引擎何时把图像显示出来：

- `VK_PRESENT_MODE_FIFO_KHR`：等到下一个垂直消隐期（VBLANK）再更新图像，不会撕裂。它是唯一要求必须支持的模式，效果等同于垂直同步。
- `VK_PRESENT_MODE_MAILBOX_KHR`：同样等垂直消隐期，但只保留最新的一个待呈现请求，其余的被替换掉。
- `VK_PRESENT_MODE_IMMEDIATE_KHR`：立即更新，可能出现撕裂。

&nbsp;

**创建交换链**

```c++
VkSwapchainCreateInfoKHR createInfo{};
createInfo.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
createInfo.surface = surface;
createInfo.minImageCount = imageCount;
createInfo.imageFormat = chosen.format;
createInfo.imageColorSpace = chosen.colorSpace;
createInfo.imageExtent = extent;
createInfo.imageArrayLayers = 1;
createInfo.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
createInfo.preTransform = caps.currentTransform;
createInfo.compositeAlpha = pickCompositeAlpha(caps.supportedCompositeAlpha);
createInfo.presentMode = presentMode;
createInfo.clipped = VK_TRUE;
createInfo.oldSwapchain = m_swapchain;
```

- `minImageCount`：应用需要的最少图像数，必须不小于 `caps.minImageCount`。demo7 取 `minImageCount + 1`，再按 `maxImageCount` 截断，多一张可以让 GPU 绘制下一帧时不必等屏幕。
- `imageFormat`、`imageColorSpace`：必须取自查询到的组合。demo7 优先选 `VK_FORMAT_B8G8R8A8_SRGB` 加 `VK_COLOR_SPACE_SRGB_NONLINEAR_KHR`。
- `imageExtent`：图像尺寸。窗口尺寸固定时取 `currentExtent`。
- `imageArrayLayers`：每张图像的层数，普通窗口是 1。
- `imageUsage`：声明要怎么使用这些图像，必须是 `supportedUsageFlags` 的子集。demo7 用 `TRANSFER_DST` 来清屏，用 `COLOR_ATTACHMENT` 供以后绘制。
- `preTransform`：呈现前对图像做的变换。填 `currentTransform` 表示不额外旋转。
- `compositeAlpha`：与桌面其他窗口合成时的 alpha 处理方式，必须取自 `supportedCompositeAlpha`。
- `clipped`：允许平台丢弃被其他窗口遮住的像素。demo7 不读回图像内容，设为 `VK_TRUE`。
- `imageSharingMode`：图形队列族和呈现队列族不同时用 `CONCURRENT` 并列出两个族，否则用 `EXCLUSIVE`。
- `oldSwapchain`：重建时填旧的交换链，见下文。

> 传入 `oldSwapchain` 后，旧交换链立即进入退役状态，即使新交换链创建失败也一样。

创建之后用 `vkGetSwapchainImagesKHR` 取出图像，再为每张建一个 `VkImageView`。图像数量可能多于 `minImageCount`，所以要先查数量、再取图像，调用两次。

&nbsp;

**获取图像**

```c++
VkResult result = vkAcquireNextImageKHR(device, swapchain.handle(), UINT64_MAX,
	acquireSemaphores[slot].handle(), VK_NULL_HANDLE, &imageIndex);
```

`vkAcquireNextImageKHR` 向呈现引擎申请一张可以用的图像，返回它在图像数组里的下标。没有空闲图像时它会等待，第三个参数是超时时间。第四个参数是一个信号量，图像可用时它被触发，后面的命令要等它。

需要处理的返回值：

- `VK_ERROR_OUT_OF_DATE_KHR`：交换链和 surface 已经不匹配，比如窗口大小变了，这张图像不能用，必须重建交换链。
- `VK_SUBOPTIMAL_KHR`：还能用，但条件不再是最优的。demo7 用这一帧继续渲染，同时标记重建。

> 取到图像后，必须先用同步原语确认呈现引擎已经读完这张图像，才能修改它。demo7 用获取信号量来保证这一点。

&nbsp;

**清屏**

图像有布局（layout）这个属性，表示它当前为哪种访问方式做了优化。对图像做某种操作之前，要先用屏障把它转换到对应的布局。demo7 的顺序是：

```c++
toTransfer.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
toTransfer.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
```

第一道屏障把图像转到 `TRANSFER_DST_OPTIMAL`。旧布局填 `UNDEFINED`，表示不关心原有内容，因为整张图像马上要被覆盖。

```c++
vkCmdClearColorImage(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &clearColor, 1, &range);
```

`vkCmdClearColorImage` 用一种颜色填满图像。图像必须带有 `TRANSFER_DST` 用途，处于 `TRANSFER_DST_OPTIMAL` 布局，并且格式不能是深度模板或压缩格式。

```c++
toPresent.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
toPresent.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
```

第二道屏障把图像转到 `PRESENT_SRC_KHR`，呈现引擎只从这个布局读取图像。

&nbsp;

**呈现**

```c++
VkPresentInfoKHR presentInfo{};
presentInfo.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
presentInfo.waitSemaphoreCount = 1;
presentInfo.pWaitSemaphores = signalSemaphores;
```

`vkQueuePresentKHR` 把图像交给呈现引擎显示，同时交还对这张图像的使用权。之后不能再使用它，除非重新获取。`pWaitSemaphores` 列出呈现之前要等待的信号量，demo7 等的是渲染完成信号量。返回值里同样会出现 `VK_ERROR_OUT_OF_DATE_KHR` 和 `VK_SUBOPTIMAL_KHR`。

```c++
result = vkQueuePresentKHR(presentQueue, &presentInfo);
```

队列必须支持向这个 surface 呈现，demo7 用 `device.presentQueue()`。

&nbsp;

**窗口变化**

交换链创建之后，图像尺寸不能改。窗口大小变了，只能建一个新的替换掉。demo7 把重建放在帧循环的开头：

```c++
if (!resizeRequested)
{
	return true;
}
resizeRequested = false;
```

`resizeRequested` 由窗口的尺寸变化事件置位。重建之前先查一次 surface 的能力：

- 尺寸是 0 时不重建，等窗口恢复。
- 尺寸和当前交换链一致时不重建。
- 否则调用 `swapchain.create`，`oldSwapchain` 填当前交换链的句柄。创建成功后销毁旧的图像视图和交换链。

重建之前要调用 `device.waitIdle()`，因为交换链里的图像可能还在被 GPU 使用。重建之后图像数量可能变化，渲染信号量是按图像分配的，所以 demo7 按新的数量重新创建它们。

`resizeRequested` 是 `runVkPresent` 的局部变量，它的地址被传进窗口的回调。回调 lambda 要按值捕获这个指针，不能按引用捕获函数参数，否则函数返回后指针悬空。

&nbsp;

**所有权**

`Swapchain` 和 `Buffer` 一样是资源对象，不可拷贝，可移动。它拥有交换链句柄和图像视图，销毁时先销毁视图，再销毁交换链。交换链属于逻辑设备，必须先于 device 销毁。

&nbsp;

## 2. 同步

`vkQueueSubmit` 只是提交而不等待，CPU 会立刻往下走，GPU 在后台执行。每帧循环里有三个时刻需要对齐：

- GPU 已经完成某帧，才能复用该帧用过的命令缓冲。
- 呈现引擎完成对某张交换链图像的上一次读取后，GPU 才能再次向该图像写入后续帧。
- GPU 写完图像，呈现引擎才能显示它。

围栏（`VkFence`）解决第一个，让 CPU 等 GPU。信号量（`VkSemaphore`）解决后两个，让 GPU 上的两项工作之间排好先后。

&nbsp;

**信号量**

信号量（`VkSemaphore`）是一个同步对象，用来给 GPU 上的两项工作排先后。它不保存数据，只有状态。Vulkan 有二进制和时间线两种信号量，demo7 只用二进制信号量，它有未触发、已触发两种状态。

```c++
VkSemaphoreCreateInfo semaphoreInfo{};
semaphoreInfo.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore);
```

信号量靠两种操作工作，两种操作都写在队列操作里：

- 触发（signal）：把状态改成已触发。
- 等待（wait）：所在的队列操作停在这里，直到信号量变成已触发，然后把它改回未触发。

两项工作共用一个信号量，先做的那项在结束时触发它，后做的那项在开始前等待它，后一项就一定排在前一项之后。等待和触发都由 GPU 在执行队列操作时完成，CPU 不参与。

等待的操作要指明等到哪个阶段为止，在这个阶段之前的阶段不用等：

```c++
submitInfo.waitSemaphoreCount = 1;
submitInfo.pWaitSemaphores = waitSemaphores;
submitInfo.pWaitDstStageMask = waitStages;
```

demo7 等待的阶段是 `TRANSFER`，也就是清屏之前必须等到信号量。触发的一方在提交里声明：

```c++
submitInfo.signalSemaphoreCount = 1;
submitInfo.pSignalSemaphores = signalSemaphores;
```

> 一个二进制信号量不能在已触发的状态下再次被触发，要等它的等待方执行完，它才回到未触发状态。

&nbsp;

**飞帧**

每帧都要用一组同步对象和命令缓冲。如果只有一组，每帧提交后 CPU 必须等 GPU 做完才能录下一帧。CPU 和 GPU 就串行了。

飞帧（frames in flight）就是准备几组，轮换使用，让 CPU 录制第 N 帧时 GPU 还可以执行第 N-1 帧。

```c++
constexpr std::uint32_t kFramesInFlight = 2;
zvk::Fence fences[kFramesInFlight];
zvk::Semaphore acquireSemaphores[kFramesInFlight];

std::vector<zvk::Semaphore> renderSemaphores;
```

每个飞帧资源组包含一张围栏、一个获取信号量、一个命令缓冲；飞帧资源组又被称为槽。

每帧开始时先选出本帧的槽，并等它的围栏：

```c++
const std::uint32_t slot = static_cast<std::uint32_t>(frame % kFramesInFlight);
if (!fences[slot].wait())
```

围栏触发，说明这个槽上一帧的工作 GPU 已经全部做完，它的命令缓冲和获取信号量都可以复用。围栏创建时带 `VK_FENCE_CREATE_SIGNALED_BIT`，因为第 0 帧之前没有提交过，第一次等待要能直接通过。

&nbsp;

**一帧的顺序**

第 1 步：

一帧开始时，CPU 先按 `slot = frame % kFramesInFlight` 选出本帧要用的槽，然后调用 `fences[slot].wait()` 等围栏。这个围栏由上一帧第 3 步提交完成时由 GPU 触发，所以它一旦触发，就说明这个槽上一帧的 GPU 工作已经全部做完。

此时这个槽可以复用：命令缓冲可以重新录制，`acquireSemaphores[slot]` 也可以再次使用。围栏创建时带 `VK_FENCE_CREATE_SIGNALED_BIT`，是为了第 0 帧之前没有提交过时，第一次等待能直接通过。

&nbsp;

第 2 步：

接着 CPU 调用获取交换链图像的接口，拿到本帧的 `imageIndex`。

获取图像成功时，呈现引擎会触发 `acquireSemaphores[slot]`。注意，这时只是获取信号量被触发了，GPU 还不能马上写这张图；GPU 必须等到第 3 步提交里的 wait 通过后，才能开始写 `imageIndex`。

&nbsp;

第 3 步：

第 3 步提交前，CPU 必须先复位围栏：`fences[slot].reset()`。因为围栏触发后会保持已触发状态，如果不先复位，下一帧的 `fences[slot].wait()` 会直接通过，等于没有等 GPU 做完。

复位之后，CPU 调用 `vkQueueSubmit` 提交清屏，写图命令。这次提交会让 GPU 队列等待 `acquireSemaphores[slot]`，等待阶段是 `TRANSFER`，也就是清屏之前必须等到获取信号量。wait 通过后，GPU 才可以开始向刚获取的 `imageIndex` 写入。提交的命令全部执行完时，GPU 会触发两个对象：触发 `renderSemaphores[imageIndex]`，表示这张图已经写完；同时触发 `fences[slot]`，表示这个槽本次提交的工作已经完成，下一轮该槽可以复用。



第 4 步：

呈现队列调用 `vkQueuePresentKHR` 时等待 `renderSemaphores[imageIndex]`。这个信号量由第 3 步提交完成时 GPU 触发，所以呈现等到它，就说明 GPU 已经写完这张图。wait 通过后，呈现引擎才可以显示 `imageIndex`；同时这个渲染信号量回到未触发状态，同一张图下次提交完成时可以再次触发它。

渲染信号量按交换链图像分配，而不是按帧槽分配，因为它的 wait 在呈现里，围栏管不到呈现；如果按槽复用，轮到同一个槽时上一次呈现可能还没执行 wait，这时再触发同一个信号量就违规了。按图像分配则安全，同一张图像再次被获取成功，说明呈现引擎已经处理完它上一次的呈现，对应的渲染信号量必然已经等待完毕。

&nbsp;

可以概括为：第 1 步 CPU 等围栏，等的是上一帧第 3 步提交做完；第 2 步获取图像时触发获取信号量；第 3 步提交前先复位围栏，GPU 等获取信号量通过后写图，写完触发渲染信号量和围栏；第 4 步呈现等渲染信号量通过后显示图像。

&nbsp;

**两个信号量**

获取信号量：获取图像时触发，提交时等待。它保证呈现引擎读完这张图像之后，GPU 才开始写。

渲染信号量：提交的命令执行完时触发，呈现时等待。它保证 GPU 写完这张图像之后，呈现引擎才显示它。

两者按不同的单位分配。获取信号量的等待写在提交里，围栏触发就说明这次等待已经做完，所以它可以按帧槽分配。渲染信号量的等待在呈现里，围栏管不到呈现：轮到同一个槽时，上一次的呈现可能还没有执行它的等待，这时再触发同一个信号量就违反了上面的规则。demo7 因此给每张交换链图像单独配一个渲染信号量，提交时用 `renderSemaphores[imageIndex]`。一张图像被再次取到，说明呈现引擎已经处理完它上一次的呈现，对应的渲染信号量必然已经等待完毕。

去掉这两个信号量，命令依然能提交，但 GPU 可能在呈现引擎读图的同时写图，呈现也可能拿到写到一半的图像。

&nbsp;

# 7. 图形管线与三角形绘制

在上文中，我们已经能把清屏结果呈现到窗口，但 GPU 做的仍然只是并行填充一块内存。要画出三角形，还需要着色器和图形管线。

&nbsp;

## 1. 着色器

**GLSL 与 SPIR-V**

GPU 上执行的着色器代码用 GLSL 编写。Vulkan 不接受 GLSL 文本，只接受一种标准化的二进制中间表示SPIR-V。所以项目源码选择在构建时编译成 .spv 字节码。三角形的顶点着色器：

```c++
#version 450

vec2 positions[3] = vec2[](
    vec2(0.0, -0.5),   // 上中(红)
    vec2(0.5, 0.5),    // 右下(绿)
    vec2(-0.5, 0.5)    // 左下(蓝)
);

vec3 colors[3] = vec3[](
    vec3(1.0, 0.0, 0.0),
    vec3(0.0, 1.0, 0.0),
    vec3(0.0, 0.0, 1.0)
);

layout(location = 0) out vec3 fragColor;

void main()
{
    gl_Position = vec4(positions[gl_VertexIndex], 0.0, 1.0);
    fragColor = colors[gl_VertexIndex];
}
```

顶点着色器每个顶点执行一次。`gl_VertexIndex` 是本次顶点的编号，由绘制命令给出；没有顶点缓冲时，编号被用来索引写死的常量数组。`gl_Position` 是输出，顶点的裁剪空间坐标，这里 z 取 0、w 取 1，落进标准立方体内。

片元着色器每个片元执行一次：

```c++
#version 450

layout(location = 0) in vec3 fragColor;

layout(location = 0) out vec4 outColor;

void main()
{
    outColor = vec4(fragColor, 1.0);
}
```

`outColor` 写入颜色附件。三个顶点各带一份 fragColor，片元拿到的是三份按位置插值的结果，所以屏幕上是三色渐变，而不是三个纯色块。两个着色器的入口点都叫 main，SPIR-V 模块的入口点按名字查找。

&nbsp;

**编译时嵌入**

着色器源码放在 `assets/shader/`。程序运行时不读任何文件：构建链在编译期把 GLSL 变成 C++ 数组，编进可执行文件。

GLSL 源文件 -- glslc --> .spv 字节码 -- CMake 脚本 --> C++ 头文件 -- #include --> 程序内常量

链条封在 `vwz_embed_shaders`（`cmake/embedshaders.cmake`）里：

- 每个着色器一条 `add_custom_command`：声明产物（构建目录里的 .spv）、命令（glslc，`--target-env=vulkan1.3` 声明目标环境）、依赖（GLSL 源文件）。改一个着色器只重编它，不改就全部跳过。
- .spv 是构建期才生成的二进制，配置期不存在，所以"打包成头文件"这步也必须在构建期执行：用 `cmake -P` 的脚本模式跑 `embed-spirv.cmake`。
- 脚本把每个 .spv 的字节按小端序每 4 字节拼成一个 `std::uint32_t`。这个字序正是 `vkCreateShaderModule` 接口的要求：`pCode` 的类型是 `uint32_t*`，`codeSize` 是字节数。
- 产物是一个生成头文件，形如 `inline constexpr std::uint32_t kTriangleVert[]` 与 `kTriangleVertSize`，放在 `namespace shaders` 里。名字按文件名生成：`triangle.vert` 去扩展名、分段、每段首字母大写、加 k 前缀。
- 一个 `add_custom_target` 汇总头文件这个产物，`add_dependencies` 保证可执行文件编译前头文件已就绪，`target_include_directories` 把生成目录加进包含路径。

新增着色器只需往调用处加一行：

```cmake
vwz_embed_shaders(${PROJECT_NAME}
    SOURCES
        "${CMAKE_SOURCE_DIR}/assets/shader/triangle.vert"
        "${CMAKE_SOURCE_DIR}/assets/shader/triangle.frag"
)
```

运行时零文件依赖，可执行文件单文件即可运行，也不存在工作目录不对导致加载失败的问题。

&nbsp;

**着色器模块**

字节码进入 Vulkan 的入口是着色器模块：

```c++
VkShaderModuleCreateInfo createInfo{};
createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
createInfo.codeSize = size;
createInfo.pCode = code;

vkCreateShaderModule(device, &createInfo, nullptr, &m_module);
```

> 若 `pCode` 指向 SPIR-V 代码，`codeSize` 必须是 4 的倍数（VUID-VkShaderModuleCreateInfo-codeSize-08735）。

SPIR-V 以 32 位字为单位，字节长度必须是 4 的倍数；`zvk::ShaderModule::create` 的参数检查会拒绝不满足的输入。

模块只是管线的编译输入。管线创建时把模块中的代码翻译进管线自身的表示，创建完成后模块不再被引用，可以立刻销毁。demo8 在创建管线之后马上释放两个模块，管线长期独立存在。

&nbsp;

## 2. 图形管线

图形管线是"怎么画"的完整配置：顶点怎么变成图元、图元怎么光栅化、片元怎么合成进附件。它由一份 `VkGraphicsPipelineCreateInfo` 描述，主体是各管一段的子结构，由 `zvk::GraphicsPipeline::create` 封装：

```c++
zvk::GraphicsPipeline pipeline;
pipeline.create(device.handle(), vertModule, fragModule, swapchain.format());
```

**可编程阶段**

```c++
stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
stages[0].module = vert.handle();
stages[0].pName = "main";
```

demo8 挂两个阶段：顶点与片元。`pName` 指定入口点的名字——模块里可以有多个入口点，按名字查找。

&nbsp;

**固定功能状态**

阶段之间的段落不可编程，由各子结构配置：

- 顶点输入：怎么从缓冲取顶点属性。demo8 没有顶点缓冲，绑定和属性描述计数为 0——这是"没有顶点缓冲"的准确表达，不是"忘了配"。
- 图元装配：`TRIANGLE_LIST`，每 3 个顶点拼一个独立三角形。
- 视口/裁剪：只声明数量，各 1 个；矩形是动态状态，录制时下发。
- 光栅化：`FILL` 填充、不剔除、线宽 1.0。
- 多重采样：单采样。
- 颜色混合：不混合，片元输出直写附件，写入掩码开 RGBA 四通道。

&nbsp;

**管线布局**

管线布局声明管线配套的资源：它要用哪些描述符集、哪些推送常量。demo8 的三角形不需要任何资源，布局为空，但空布局也是一个要显式创建的 Vulkan 对象，由管线持有。

&nbsp;

**动态渲染声明**

传统 Vulkan 把"渲染写入哪些附件、怎么清、怎么存"编成 `VkRenderPass` 和 `VkFramebuffer` 两个对象，管线创建时绑定 RenderPass。动态渲染（Vulkan 1.3 核心）去掉了它们：渲染目标的信息在每次录制时直接声明，管线上只保留"格式契约"：

```c++
renderingInfo.colorAttachmentCount = colorCount;
renderingInfo.pColorAttachmentFormats = colorFormats;
renderingInfo.depthAttachmentFormat = depthFormat;

pipelineInfo.pNext = &renderingInfo;
pipelineInfo.renderPass = VK_NULL_HANDLE;
```

`VkPipelineRenderingCreateInfo` 挂在创建信息的 `pNext` 上，声明管线将来输出到什么格式的附件；录制时实际附件的格式必须与之一致，否则校验层报错。`renderPass` 留空，是动态渲染中"没有 RenderPass"的准确表达。

> 使用 `vkCmdBeginRendering` 需要启用 dynamicRendering 特性（VUID-vkCmdBeginRendering-dynamicRendering-06446）。

&nbsp;

**动态状态**

```c++
const VkDynamicState dynamicStates[] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
```

列进动态清单的状态，创建时不给终值，改值不需要重建管线。视口和裁剪是动态的，所以窗口尺寸变化、交换链重建之后管线原样复用，每帧录制时按新尺寸下发。

&nbsp;

**所有权**

`ShaderModule` 和 `GraphicsPipeline` 都是资源对象，不可拷贝，可移动。管线与布局都属于逻辑设备，销毁顺序先管线后布局，必须先于设备销毁。

&nbsp;

## 3. 渲染与绘制

管线就绪后，帧循环的骨架沿用 demo7：选槽、等围栏、获取图像、复录命令缓冲、提交、呈现。变化都在命令缓冲的录制内容里，另有一处等待阶段的调整。

**布局迁移**

demo7 的写图路径是传输：`UNDEFINED -> TRANSFER_DST` 清屏再迁走。demo8 的写图路径是渲染：GPU 以颜色附件的形式写图，布局目标换成 `COLOR_ATTACHMENT_OPTIMAL`：

```c++
toColor.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
toColor.newLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
toColor.srcAccessMask = 0;
toColor.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

vkCmdPipelineBarrier(cmd,
    VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
    VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, ...);
```

渲染结束后再从 `COLOR_ATTACHMENT_OPTIMAL` 迁到 `PRESENT_SRC_KHR` 交给呈现。`srcAccessMask` 取 0 是因为旧内容会被附件的 loadOp 丢弃，无须等谁读完。

&nbsp;

**附件与渲染范围**

渲染目标不是对象，是两条录制时现填的结构：

```c++
colorAttachment.imageView = imageView;
colorAttachment.imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
colorAttachment.clearValue = clearValue;
```

`loadOp` 是渲染开始时对附件旧内容的处置：CLEAR 表示丢弃并填入 clearValue——demo7 用 `vkCmdClearColorImage` 显式清屏，这是渲染路径的对应物。`storeOp` 是渲染结束时的处置：STORE 表示把渲染结果写回，供呈现使用。

`VkRenderingInfo` 把附件和渲染范围装在一起，范围本帧等于交换链 extent：

> 开始一个渲染实例之后，命令缓冲就处于可录制绘制命令的状态（vkCmdBeginRendering）。

```c++
vkCmdBeginRendering(cmd, &renderingInfo);
// ... 绘制 ...
vkCmdEndRendering(cmd);
```

绘制命令只能录在这对调用之间。

&nbsp;

**视口与绑定**

进入渲染会话后补上动态状态并绑定管线：

```c++
const VkViewport viewport{ 0.0f, 0.0f,
    static_cast<float>(extent.width), static_cast<float>(extent.height), 0.0f, 1.0f };

vkCmdSetViewport(cmd, 0, 1, &viewport);
vkCmdSetScissor(cmd, 0, 1, &scissor);
vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.handle());
```

视口是 NDC 到图像坐标的映射：前四项定位并缩放 x、y，后两项是深度范围。这组值每帧从交换链 extent 现取。

&nbsp;

**绘制**

```c++
vkCmdDraw(cmd, 3, 1, 0, 0);
```

四个参数依次是 vertexCount、instanceCount、firstVertex、firstInstance。执行时 GPU 按当前图元拓扑取 3 个连续顶点索引拼出三角形，实例绘制 1 次；`gl_VertexIndex` 就从这组连续编号里取值。

光栅化把三角形覆盖的每个像素生成片元，各执行一次片元着色器；片元的输入属性按它在三角形内的位置插值，输出直写进颜色附件。渲染结束、storeOp 写回、布局迁到 `PRESENT_SRC` 之后，第 6 课的呈现链路把图像送上屏幕。

&nbsp;

**等待阶段**

demo7 提交里等获取信号量的阶段是 `TRANSFER`：清屏之前必须等到。demo8 换成 `COLOR_ATTACHMENT_OUTPUT`：本帧第一个碰这张图像的动作是渲染时的附件写入，等到颜色输出阶段之前即可，在此之前不写图的命令不被阻塞。

其余同步与 demo7 完全一致：提交完成时触发 `renderSemaphores[imageIndex]` 和 `fences[slot]`，呈现等渲染信号量，槽靠围栏轮换。重建时交换链换新，管线不动，渲染信号量按新图像数量重建。

&nbsp;

