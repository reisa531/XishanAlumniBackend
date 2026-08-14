# API 实施状态

基线：`API.md` 共 90 个接口。`src/core/endpoint_catalog.cpp` 已登记全部方法和路径，测试固定总数并检查重复项。

## 状态定义

- `Catalogued`：路由已登记，但仍是占位处理器。
- `Foundation`：通用解析、鉴权、校验、错误映射已可用。
- `Implemented`：业务、持久化和权限策略均完成。
- `Verified`：通过契约、集成和关键并发测试。

当前所有 90 个接口均为 `Catalogued`，尚无接口达到 `Implemented`。额外的 `GET /health` 已实现，但它不是 `API.md` 的业务接口。

## 模块覆盖

| 模块 | 接口数 | 当前状态 | 建议里程碑 |
|---|---:|---|---|
| 账户与身份 | 8 | Catalogued | M1 |
| 班级与申请 | 15 | Catalogued | M2 |
| 班级访客 | 8 | Catalogued | M3 |
| 帖子、评论与收藏 | 9 | Catalogued | M4 |
| 社区与发现 | 8 | Catalogued | M4 |
| 班级相册 | 6 | Catalogued | M5 |
| 通知与 Web Push | 6 | Catalogued | M6 |
| 管理后台与更新日志 | 9 | Catalogued | M6 |
| 群聊与私信 | 6 | Catalogued | M5 |
| 搜索、关心与轮询 | 4 | Catalogued | M5 |
| 反馈与举报 | 4 | Catalogued | M6 |
| 用户主页与隐私 | 6 | Catalogued | M3 |
| 文件上传 | 1 | Catalogued | M5 |
| **合计** | **90** |  |  |

## 骨架响应约定

- `GET /health`：200，返回服务名、版本、环境和 `status: ok`。
- 公开占位接口（注册、登录）：501 `{"error":"接口尚未实现"}`。
- 受保护接口缺少 Bearer header：401 `{"error":"请先登录"}`。
- 受保护接口提供 Bearer header：在会话仓储未完成前仍返回 401 `{"error":"会话服务尚未实现"}`。

占位行为必须在相应控制器及契约测试完成后才能移除。

## 契约追踪规则

1. 修改 `API.md` 的路径或方法时，同一提交必须修改端点目录及总数测试。
2. 实现接口时增加一组成功契约测试，以及 400/401/403/404/409 中适用的错误测试。
3. 响应对象应按 API 文档做字段级断言，不只断言状态码。
4. 若为修复安全问题而有意偏离旧行为，在此文件和变更日志记录兼容影响。

