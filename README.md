
# 基于 Qt/C++ 的工业 Modbus 数据采集与监控系统

## 项目简介

本项目是一个基于 Qt/C++ 开发的工业上位机监控系统。采用模块化与配置驱动的设计思想，实现 Modbus TCP/RTU 双协议的设备数据采集、实时曲线绘制、数据持久化与异常报警。

## 核心架构

- **DeviceTransport（通信层）**：基于 QModbus 封装，支持 TCP/RTU 动态切换，使用状态机与看门狗机制处理断线重连与防死锁。
- **JsonParser（配置层）**：解析外部 JSON 模板，动态生成采集任务（设备 IP、从站号、寄存器地址等），实现“配置驱动”。
- **DataRepository（数据层）**：集成 MySQL，使用事务机制实现采集数据的批量入库与 CSV 导出。
- **AlarmEngine（报警层）**：独立阈值判断，解耦业务逻辑与 UI 渲染。

## 技术栈

C++, Qt5, QModbus, QtSerialBus, MySQL, QCustomPlot, JSON 解析。

## 踩坑记录

见仓库内的 `Bugs.md`（记录多线程生命周期、Qt Lambda 捕获、TCP 粘包等实战疑难杂症）。
