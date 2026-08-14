# 架构设计

## 1. 目标与边界

本次重写首先保证 `API.md` 描述的路径、HTTP 方法、鉴权级别和响应格式可追踪，再逐步迁移业务。现阶段不复制原 Node.js 的“全量 JSON 常驻内存 + 整文件覆盖”实现，也不保留文档第 17 节列出的安全缺陷。

主要目标：

1. 保持现有前端可逐接口切换，第一阶段不主动改变已有 URL 和字段。
2. HTTP、业务规则、持久化和外部能力分离，使核心规则能脱离 Crow 测试。
3. 默认拒绝未完成的鉴权和权限判断，不用临时放行换取表面可用。
4. 为事务、分页、审计、文件生命周期和多实例部署预留明确边界。

## 2. 分层与依赖方向

```text
Crow route / middleware
          |
          v
Controller + DTO validation
          |
          v
Application use case --------> external ports (push, clock, id generator)
          |
          v
Domain model + policy
          ^
          |
Repository interfaces <------- PostgreSQL / test adapters
```

- `app`：组合根，创建 Crow、注册路由、装配依赖和启动监听。
- `config`：只负责读取并验证环境配置，不承载业务默认凭据。
- `core`：框架无关的协议元数据、错误类型及通用值对象。当前端点目录位于这里。
- `http`（下一阶段）：控制器、请求 DTO、序列化、异常到 HTTP 的映射。
- `application`（下一阶段）：用例编排和事务边界，例如 `RegisterUser`、`ReviewJoinApplication`。
- `domain`（下一阶段）：实体、值对象、权限策略和状态转换，不引用 Crow/SQL。
- `infrastructure`（下一阶段）：PostgreSQL、文件存储、Web Push、密码 KDF 和系统时钟适配器。

依赖只能从外层指向内层。控制器不得直接拼 SQL，仓储不得返回 Crow JSON。

## 3. 路由策略

`src/core/endpoint_catalog.cpp` 是 `API.md` 到代码的第一层映射，记录每个端点的：

- HTTP 方法和不含查询串的路径；
- 模块；
- 粗粒度访问级别；
- 人类可读用途。

应用启动时从目录动态注册 Crow 路由。业务迁移时，目录项不会消失，而是由模块控制器接管。权限中的“conditional”仅表示必须由资源策略进一步判定，不能等价为“已登录即可”。

未知路径沿用 Crow 的 404；完成 HTTP 基础设施时应增加统一 catch-all，使其严格返回 `{"error":"接口不存在"}`。

## 4. 建议模块边界

| 模块 | 聚合/核心对象 | 关键依赖 |
|---|---|---|
| Identity | User、Session、Credential | KDF、TokenGenerator、UserRepository |
| Class | Class、Membership、Create/Join/DissolveApplication | ClassRepository、NotificationPort |
| Visitor | VisitApplication、Visitor、InviteApplication | ClassPolicy、NotificationPort |
| Content | Post、Comment、Reaction、VisibilityPolicy | PostRepository、MediaReferencePort |
| Forum | Forum、ForumMembership | ForumRepository、ContentPolicy |
| Album | Album、AlbumItem | FileStore、MediaReferencePort |
| Messaging | ClassMessage、DirectMessage、PollCursor | MessageRepository |
| Profile | Profile、PrivacyPolicy、AccessRequest、Care | ProfileRepository |
| Notification | Notification、PushSubscription | WebPushPort |
| Moderation | Feedback、AuditEvent、Admin command | AuditRepository |

跨模块交互通过 ID、只读查询接口或应用事件完成，避免共享可变实体。

## 5. 数据与事务

建议正式实现采用 PostgreSQL，而不是继续使用 `db.json`。理由是接口中存在大量多对象状态转换、唯一性约束、列表筛选和并发写入，关系数据库可提供事务、索引、外键和可靠迁移。

首批表建议按以下顺序建立：

1. `users`、`credentials`、`sessions`；
2. `classes`、`class_memberships`、三类班级申请；
3. `posts`、`post_media`、`comments`、`likes`、`favorites`、可见范围表；
4. `forums`、`visitors`、`albums`、`messages`、`profiles`；
5. `notifications`、`push_subscriptions`、`feedback`、`audit_events`。

每个写用例使用一个数据库事务。HTTP 响应只能在事务提交成功后产生。数据库时间统一保存 UTC；对外仍输出毫秒 Unix 时间戳以兼容现有客户端。

迁移工具建议选用可审阅的版本化 SQL 文件，命名如 `migrations/0001_identity.sql`，CI 中对空数据库执行全部迁移并运行集成测试。

## 6. 鉴权与安全基线

- 客户端现有 `passwordHash` 视为“密码等价物”，服务端仍必须使用 Argon2id 做带盐 KDF；禁止只做一次 SHA-256。
- Session token 只在创建时返回明文；数据库保存 SHA-256 摘要，并记录创建、最后活动、绝对过期、撤销时间和设备信息。
- 登录/注册按 IP 与身份组合限流。代理后的真实 IP 只信任明确配置的反向代理。
- 超管由显式初始化命令或一次性环境输入创建，不在源码和默认配置中放账号密码。
- 资源权限集中为策略对象，例如 `CanViewPost`、`CanModerateClass`、`CanViewProfile`，列表查询与详情查询必须复用同一策略语义。
- 管理操作、封禁、删除、审核和权限转让写入追加式审计日志。
- 请求体、列表上限、文本长度和媒体 MIME 在 DTO 边界统一校验。

## 7. 文件与异步任务

文件上传应采用“暂存 -> 魔数识别 -> 生成服务端文件名 -> 绑定业务对象 -> 清理未绑定文件”的流程。文件存储抽象为 `FileStore`，本地目录是开发适配器，生产环境可换对象存储。

Web Push 和大规模通知不应阻塞 HTTP 事务。事务内写入 outbox 事件，由独立 worker 投递并记录重试；接口只确认通知任务已经可靠入库。

## 8. 运行可观测性

- `/health`：进程存活检查，当前已实现；后续另加依赖就绪检查。
- 结构化日志：请求 ID、用户 ID、路由名、状态码、耗时；不记录 token、密码和私密正文。
- 指标：请求量/延迟/错误、数据库连接池、登录失败、推送队列和孤儿文件。
- 统一异常边界：已知业务错误映射到 API 状态码，未知异常记录请求 ID 后返回不泄露内部信息的 500。

## 9. 关键架构决策

| 决策 | 当前结论 | 何时复审 |
|---|---|---|
| C++ 标准 | C++20 | Crow/编译器基线变化时 |
| Web 框架 | Crow | 完成第一组真实控制器后 |
| 数据库 | PostgreSQL（建议） | 部署约束明确前确认 |
| API 兼容 | 先兼容现有 `/api/*` | 客户端可统一升级时设计 v2 |
| 上传 | 原始 body 暂时兼容，内部使用 FileStore | 客户端支持预签名上传时 |
| 实时消息 | 先保留轮询 | 有明确并发规模后评估 WebSocket |
