# README.md
## 项目简介 syh_cpp_project_01
基于 C++ 实现三种主流线程池，适配 Visual Studio 编译环境，包含固定容量线程池、缓存型动态线程池、工作窃取多线程池，可用于高并发任务调度学习。

## 目录结构
```
syh_cpp_project_01
├── 01_FixedThreadPool          # 固定线程池：线程数量初始化后固定，适合负载稳定场景
├── 02_CachedThreadPool         # 缓存线程池：自动扩容/回收空闲线程，适合短时大量突发任务
├── 03_WorkStealingThreadPool   # 工作窃取线程池：多队列负载均衡，多核并发性能更优
├── My_cpp_project01.slnx       # VS 解决方案文件
├── .gitignore                  # VS 编译缓存、中间产物忽略配置
└── LICENSE                     # Apache 2.0 开源协议
```

## 编译运行环境
- 编译器：Visual Studio 2019 / 2022
- C++ 标准：C++11 及以上
- 系统：Windows

## 快速启动
1. 使用 Visual Studio 打开 `My_cpp_project01.slnx`
2. 选择 Debug / Release 配置，x64 平台
3. 右键对应线程池项目 → 设为启动项目
4. 点击本地Windows调试器运行，查看并发任务执行日志

## 三种线程池特性说明
### 1. FixedThreadPool 固定线程池
- 初始化时创建固定数量工作线程，生命周期与线程池一致
- 任务阻塞队列存储待执行任务，无自动扩缩容
- 适用场景：服务器长连接、负载平稳的后台定时任务

### 2. CachedThreadPool 缓存线程池
- 无任务上限，新任务无空闲线程时自动创建新线程
- 空闲线程超时自动销毁，避免长期占用系统资源
- 适用场景：短时突发大量轻量任务，如HTTP请求处理

### 3. WorkStealingThreadPool 工作窃取线程池
- 每个线程独立私有任务队列，减少全局队列锁竞争
- 线程无任务时从其他线程队列尾部窃取任务执行
- 适用场景：CPU密集型计算、多子任务拆分并行计算

## 仓库使用说明
本项目同时同步至 Gitee + GitHub 双平台
- GitHub 地址：https://github.com/gakki-io/syh_cpp_project_01
- Gitee 地址：此前上传的个人仓库地址

### Git 提交推送命令
```bash
# 提交修改
git add .
git commit -m "修改内容说明"
# 推送到GitHub
git push github
# 推送到Gitee
git push origin master
```

## 开源协议
本项目基于 Apache License 2.0 开源，可自由商用、修改、分发，修改代码后需保留原版权声明。
详见根目录 `LICENSE` 文件。

## 后续优化计划
1. 增加任务优先级队列
2. 支持任务超时取消功能
3. 增加Linux环境编译适配（CMake）
4. 补充性能压测对比数据

---
### 使用方式
1. 在GitHub网页点 `Add a README`，直接复制全部内容粘贴保存；
2. 或者本地新建 `README.md` 文件粘贴，执行推送命令上传：
```bash
git add README.md
git commit -m "添加项目README说明文档"
git push github
```
