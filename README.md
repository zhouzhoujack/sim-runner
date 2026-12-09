# sim-runner

## 项目背景
随着光刻工艺仿真模型持续迭代，不同工艺节点需要使用不同版本的 simulation library 执行仿真任务。实际使用过程中，用户希望在同一会话进程中，根据不同工艺仿真任务选择对应版本的仿真库，从而满足新旧工艺模型验证需求；

若直接在同一进程内直接 dlopen 动态加载多个版本的 simulation library ，但不同版本仿真库存在相同的函数名及潜在的 ABI、依赖库版本差异。它们统一加载到同一进程后，容易产生符号解析冲突、函数绑定错误及运行时依赖冲突，进而影响仿真任务的稳定执行

因此，需要设计一种支持多版本 simulation library 独立加载与隔离运行的仿真执行架构：在保持用户单一会话入口的同时，将不同版本仿真库运行在相互隔离的执行环境中，并通过统一的通信接口管理仿真任务，实现不同版本仿真库的按需加载以及多个仿真任务的独立执行，避免多版本库之间的符号和运行环境冲突。

## 项目架构

整体架构如下图所示：用户侧保持单一会话入口，多版本仿真库由 SimLibManager 统一注册管理；每个仿真配置对应一个 Simulator，Simulator 内部持有 SimEngine，由其在独立子进程中拉起 SimWorker 并按需 dlopen 目标版本的仿真库；主进程与子进程之间通过「消息队列 + 共享内存」完成控制命令与批量数据交互，实现多版本库的加载隔离与多任务独立执行。

```mermaid
flowchart TB
    subgraph UI["用户入口（sim-runner 主进程）"]
        MGR["SimLibManager<br/>多版本仿真库注册与管理"]
        HANDLE["SimLibHandle<br/>v1 / v2 ...（每版本一个）"]
        SIM["Simulator<br/>每个仿真配置一个"]
    end

    subgraph ENG["引擎层"]
        ENGINE["SimEngine<br/>创建 / 管理独立子进程"]
    end

    subgraph PROC["独立子进程（隔离执行环境）"]
        WORKER["SimWorker<br/>加载并执行仿真"]
        LIB["libsimlib_v1.so / v2.so ...<br/>按需 dlopen，符号互不冲突"]
    end

    subgraph IPC["进程间通信 IPC"]
        MQ[("消息队列<br/>控制命令 / 结果通知")]
        SHM[("共享内存<br/>版图 / 参数 / 仿真结果批量数据")]
    end

    MGR -->|"addSimLib / get 注册与获取"| HANDLE
    HANDLE -->|"addSimulator 创建仿真器"| SIM
    SIM -->|"持有 SimEngine"| ENGINE
    ENGINE -->|"fork/exec 启动子进程"| WORKER
    WORKER -->|"按需 dlopen"| LIB

    SIM <-->|"doSimulation / getProgress / cancel"| MQ
    SIM <-->|"批量数据读写"| SHM
    ENGINE <-->|"转发命令 / 结果"| MQ
    WORKER <-->|"解析并回报结果"| MQ
    WORKER <-->|"结果写入共享内存"| SHM
```

各层职责说明如下：

- **仿真库注册与管理**：由 SimLibManager 统一管理不同版本的 simulation library。用户注册仿真库时，需要提供版本标识（Version Name）及对应 .so 文件路径。SimLibManager 完成仿真库信息注册后，为每个版本生成唯一的 SimLibHandle，供后续仿真任务引用。
- **仿真器创建**：用户根据具体工艺节点及仿真需求创建仿真配置，配置中指定所使用的 simulation library 版本及相关仿真参数。系统根据配置关联的 SimLibHandle 创建对应的 Simulator 实例。Simulator 作为用户侧仿真接口，对外提供统一的仿真操作 API
- **创建独立仿真进程**：Simulator 内部持有 SimEngine，负责仿真执行环境的创建与生命周期管理。当 Simulator 初始化时，SimEngine 创建独立的子进程，并在子进程中启动 SimWorker 实例。
- **加载仿真库**：SimWorker 根据 SimLibHandle 对应的 .so 路径执行 dlopen，完成仿真库加载，并通过初始化所需的 simulation function pointer。初始化完成后，进入等待状态，持续接收来自主进程 Simulator 的仿真控制命令。
- **仿真任务执行**：用户在工具界面完成仿真参数配置后，通过 Simulator 调用 doSimulation() 执行仿真任务。doSimulation() 为同步阻塞接口，主线程等待当前仿真任务执行完成；同时支持 cancel 操作，在用户取消任务时向 SimWorker 发送取消指令，由 SimWorker 中断当前仿真执行并返回任务状态。
- **仿真结果获取与展示**：SimWorker 将仿真结果写入共享内存，并通过消息队列通知主进程任务完成。Simulator 根据不同结果类型提供统一的结果访问接口：getIntensity()，getContour()，getSliceData()；分别获取 Intensity、Contour、Slice 仿真结果，并将结果返回给上层业务，由工具界面进行可视化展示。


## 编译运行
```bash
# 一键编译
./compile.sh

# 运行测试用例
./build/sim-runner
```