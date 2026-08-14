# 锡山高中同学录后端分析与 API 文档

> 基于 `server.js` 当前实现整理，生成日期：2026-08-14。本文描述的是代码的实际行为，而非理想化设计。

## 1. 服务概览

- 运行时：Node.js，完全使用标准库，无 Express 等第三方 Web 框架。
- 默认地址：`http://localhost:3000`；可通过环境变量 `PORT` 修改端口。
- API 前缀：`/api/`。
- 数据文件：`data/db.json`。
- 上传目录：`uploads/`。
- 前端静态目录：`public/`。
- API 数量：路由表中 89 个 JSON API，加 1 个流式上传 API，共 90 个。

### 1.1 模块划分

| 模块 | 主要职责 |
|---|---|
| 数据层 | 初始化/迁移内存数据库；用临时文件加重命名的方式串行保存 `db.json`；首次启动创建超级管理员。 |
| 身份与权限 | 注册、登录、退出、Bearer Token 会话、实名确认、昵称及班级身份变更。 |
| 班级 | 创建/加入/解散申请，成员、管理员、创建者、班级介绍及班级群昵称管理。 |
| 访客 | 临时访问申请、长期访客邀请、权限调整、来访日志及移除访客。 |
| 内容 | 班级/年级/社区帖子、可见范围、点赞、收藏、评论、内容删除和管理审核。 |
| 社区 | 社区创建、加入、查看、成员移除和解散。 |
| 相册 | 班级相册与相册项目的创建、编辑、上传登记和删除。 |
| 消息 | 班级群聊、群公告、免打扰、私信和轮询消息聚合。 |
| 用户主页 | 主页展示、访问申请、隐私设置、教育经历、联系方式、照片墙和特别关心。 |
| 通知与推送 | 站内通知、Web Push VAPID 密钥、订阅管理及推送投递。 |
| 管理后台 | 用户、帖子、社区、建班/解散申请、反馈、全站或单用户通知管理。 |
| 文件与静态资源 | 原始二进制上传、魔数校验、静态文件响应、视频 Range 请求。 |

### 1.2 请求处理流程

1. `/api/upload` 由独立的流式处理器接管，不经过 JSON 请求体解析。
2. 其他 `/api/*` 按“HTTP 方法 + 精确路径”匹配路由表。
3. JSON 请求体最大 1 MiB；空请求体被解析为 `{}`。
4. 除注册、登录外，所有 API 都先验证 Bearer Token。
5. 处理器直接修改内存中的 `db`，随后把一次保存任务加入串行写入队列。
6. 非 API 的 `GET` 请求从 `public/` 或 `uploads/` 提供静态文件。

## 2. 通用协议

### 2.1 鉴权

除 `POST /api/register` 和 `POST /api/login` 外，所有 API 都要求：

```http
Authorization: Bearer <token>
```

Token 是登录或注册成功后返回的 48 位十六进制随机字符串。当前实现没有会话过期时间；退出登录后 Token 才会被删除。未登录统一返回：

```json
HTTP/1.1 401 Unauthorized
{"error":"请先登录"}
```

权限简称：

| 标记 | 含义 |
|---|---|
| 公开 | 无需登录。 |
| 登录 | 任意已登录用户。 |
| 成员 | 指定班级的正式成员。 |
| 访客 | 指定班级的临时或长期访客。 |
| 班管 | 指定班级管理员；多数接口也允许超级管理员。 |
| 创建者 | 班级创建者或社区发起者；是否允许超级管理员以接口实际说明为准。 |
| 超管 | `user.role === "super"`。 |

### 2.2 数据格式

- 普通 POST：`Content-Type: application/json`（服务器实际只尝试 JSON 解析，不强制检查该请求头）。
- 上传 POST：请求体直接放单个文件的二进制内容，不使用 `multipart/form-data`。
- 所有 API JSON 响应：`Content-Type: application/json; charset=utf-8`、`Cache-Control: no-store`。
- 时间字段均为 Unix 时间戳，单位为毫秒。
- 所有字符串清理默认会 `trim()` 并截断；文档中的“最大 N”表示服务端实际截断到 N 字符，未必返回校验错误。
- 成功创建资源普遍返回 HTTP 200，而不是 201。
- 删除、更新操作普遍使用 POST，而不是 DELETE/PATCH。
- 未知 API 路由返回 `404 {"error":"接口不存在"}`；错误的方法也通常表现为 404。
- 非上传 JSON 请求体超过 1 MiB、JSON 无法解析等情况返回 400。

### 2.3 通用错误结构与状态码

```json
{"error":"面向用户的错误信息"}
```

| 状态码 | 含义 |
|---|---|
| 400 | 字段缺失、格式错误、非法动作或业务参数不合法。 |
| 401 | Token 缺失、无效，或登录凭据错误。 |
| 403 | 已登录但权限不足，或资源隐私策略拒绝。 |
| 404 | 用户、班级、帖子、申请等资源不存在。 |
| 409 | 重复申请、状态已处理、名称冲突或当前状态不允许操作。 |
| 413 | 上传文件超过大小限制。 |
| 429 | 每小时上传次数超限。 |
| 503 | 维护锁定或 Web Push 不可用。 |

### 2.4 常用对象

`PublicUser`：

```json
{
  "id": "u...",
  "name": "展示名（主页昵称优先，否则注册昵称）",
  "role": "user | super",
  "classLabel": "25届高三（7）班",
  "classChanges": 0
}
```

`Media`：

```json
{"type":"image | video","url":"/uploads/m....jpg"}
```

`Post`：

```json
{
  "id": "p...",
  "scope": "class | grade | forum",
  "classId": "c...或空字符串",
  "grade": "25 或空字符串",
  "forumId": "fo...或空字符串",
  "author": "注册昵称；账号注销后显示占位文本",
  "authorId": "u...",
  "avatar": "表情或 /uploads/...",
  "nickname": "主页昵称",
  "text": "正文",
  "media": [{"type":"image","url":"/uploads/..."}],
  "visibility": "空字符串 | 部分可见 | 部分不可见",
  "likeCount": 0,
  "liked": false,
  "favorited": false,
  "favoriteCount": 0,
  "comments": [
    {
      "id":"cm...","author":"展示名","authorId":"u...","text":"评论",
      "media":[],"at":0,"replyToUserId":"","replyToName":"","mine":false
    }
  ],
  "mine": false,
  "canModerate": false,
  "moderateLabel": "管理员 | 发起者 | 空字符串",
  "createdAt": 0,
  "deleted": false,
  "deleteReason": ""
}
```

## 3. 账户与身份

### `POST /api/register` — 注册（公开）

请求：

| 字段 | 类型 | 必填 | 约束 |
|---|---|---:|---|
| `realName` | string | 是 | 真实姓名，2～8 字；兼容字段 `name`。 |
| `nickname` | string | 否 | 最大 20；为空时使用真实姓名。 |
| `passwordHash` | string | 是 | 客户端对密码计算的 64 位小写 SHA-256 hex。 |
| `grade` | string | 是 | 1～4 位数字/中文数字。 |
| `classNum` | string | 是 | 1～4 位数字/中文数字。 |
| `human` | boolean | 是 | 必须严格为 `true`。 |
| `agree` | boolean | 是 | 必须严格为 `true`。 |

成功响应：`{token, user: PublicUser, classLabel, classId, className}`。若注册班级已存在，返回其 ID/名称，否则两个字段为空。错误：400 校验失败；409 同真实姓名+班级已存在；503 维护中。

### `POST /api/login` — 登录（公开）

请求：`name`（真实姓名，最大 20）、`grade`（最大 4）、`classNum`（最大 4）、`passwordHash`（推荐，64 位 SHA-256 hex）。兼容旧客户端的 `password` 明文参数。先按“真实姓名+班级”查找；未完成实名迁移的旧账号才按注册名匹配。

成功响应：`{token, user: PublicUser, needRealName:boolean}`。错误：401 凭据错误；503 维护中且用户不在 `allowIds`。

### `POST /api/logout` — 退出（登录）

无请求字段。删除当前 Authorization Token。成功：`{ok:true}`。

### `GET /api/me` — 当前会话状态（登录）

响应：

```json
{
  "user": {},
  "needRealName": false,
  "needProfileSetup": false,
  "memberships": [{"classId":"c...","className":"...","isAdmin":false}],
  "pendingCreate": {"className":"..."},
  "pendingJoin": [{"classId":"c...","className":"..."}],
  "pendingVisits": [{"classId":"c...","className":"..."}],
  "invitations": [{"id":"ia...","classId":"c...","className":"...","inviterName":"..."}]
}
```

无待建班申请时 `pendingCreate` 为 `null`。

### `POST /api/user/change-class` — 修改注册班级（登录）

请求：`grade`、`classNum`，各 1～4 位数字/中文数字。每账号最多成功修改 2 次。成功后退出全部原班级；若新班级已存在，自动提交一份默认资料的加入申请。

成功：`{ok:true, classLabel, remaining, left:string[], autoApplied:boolean, className}`。错误：400 与当前班级相同/格式错误；403 次数耗尽；409 新身份重名，或当前用户仍是某班创建者。

### `POST /api/user/confirm-realname` — 旧账号补充实名（登录）

请求：`realName`，2～8 字。仅可完成一次，不修改展示昵称。成功：`{ok:true,message}`。错误：400 格式错误；409 已确认或同班同名冲突。

### `POST /api/user/nickname` — 修改站内昵称（登录）

请求：`nickname`，必填，最大 20。成功：`{ok:true,nickname,message}`。

### `POST /api/user/profile-setup` — 完成主页引导（登录）

无请求字段。把 `profile.setupDone` 设为 `true`。成功：`{ok:true}`。

## 4. 班级与申请

### `POST /api/create-class` — 申请创建班级（登录）

请求：`grade`、`classNum`（必填，1～4 位数字/中文数字），`position`（必填，最大 30），`contact`（最大 60），`birthday`（最大 20），`intro`（最大 500）。同名班级或待审申请不可重复；每人同时只能有一份待审建班申请。成功：`{ok:true,message}`。错误：400、409。

### `GET /api/admin/create-applications` — 建班申请列表（超管）

响应：

```json
{"applications":[{
  "id":"ca...","status":"pending | approved | rejected","createdAt":0,
  "className":"...","position":"...","contact":"...","birthday":"...","intro":"...",
  "applicantName":"...","userId":"u..."
}]}
```

按 `createdAt` 降序，包含全部状态。错误：403。

### `POST /api/admin/review-create` — 审核建班申请（超管）

请求：`id`、`action:"approve"|"reject"`。批准时创建班级，申请人成为创建者和首位管理员，并带入申请资料。成功：`{ok:true,message}`。错误：400 非法 action；403；404；409 已处理。

### `GET /api/classes` — 班级列表（登录）

响应：

```json
{"classes":[{
  "id":"c...","name":"...","grade":"25","classNum":"7","memberCount":1,
  "joined":false,"applied":false,"visitApplied":false,"hasAccess":false
}]}
```

`hasAccess` 表示当前用户是成员或访客；超级管理员虽然可查看班级，但这里不会因此自动为 `true`。

### `POST /api/join-class` — 申请加入班级（登录）

请求：`classId`（必填）、`position`（必填，最大 30）、`contact`（最大 60）、`birthday`（最大 20）、`intro`（最大 500）。成功：`{ok:true,message}`。错误：400 职务为空；404 班级不存在；409 已是成员或已有待审申请。

### `GET /api/class?id={classId}` — 班级主页（成员/访客/超管）

基础响应：

```json
{
  "id":"c...","name":"...","intro":"...",
  "announcement":{"text":"...","by":"u...","at":0},
  "creatorId":"u...","memberCount":1,"adminCount":1,
  "me":{"isMember":true,"isAdmin":false,"isCreator":false,"isVisitor":false,"longTerm":false,"position":"同学"},
  "members":[{
    "userId":"u...","name":"注册昵称","position":"...","groupNick":"...",
    "isAdmin":false,"joinedAt":0,"nickname":"...","avatar":"...","signature":"...",
    "contact":"...","birthday":"..."
  }],
  "albums":[{
    "id":"al...","title":"...","desc":"...","createdAt":0,
    "items":[{"id":"ai...","type":"image | video","url":"/uploads/...","caption":"...","userId":"u...","ownerName":"...","mine":false,"createdAt":0}]
  }]
}
```

- `announcement` 可为 `null`。
- 访客看不到成员的 `contact`、`birthday`；成员查看他人时仍受对方 `privacy.contact`、`privacy.birthday` 控制；本人和超管不隐藏。
- 临时访客访问会写入来访日志，同一用户 30 分钟内重复打开只记一次。
- 班管响应额外包含：

```json
{
  "applications":[{"id":"ja...","applicantName":"...","position":"...","contact":"...","birthday":"...","intro":"...","createdAt":0}],
  "visitApplications":[{"id":"va...","applicantName":"...","userId":"u...","message":"...","createdAt":0}],
  "visitors":[{"userId":"u...","name":"...","longTerm":true,"since":0}],
  "pendingInvites":[{"id":"ia...","name":"...","createdAt":0}],
  "log":[{"type":"view","label":"...","name":"...","userId":"u...","byName":"...","at":0,"note":"..."}]
}
```

管理日志最多返回最近 60 条。错误：403、404。

### `POST /api/class/review-join` — 审核入班申请（班管）

请求：`id`、`action:"approve"|"reject"`。批准时创建普通成员记录。成功：`{ok:true,message}`。错误：400、403、404、409。

### `POST /api/class/intro` — 编辑班级介绍（班管）

请求：`classId`、`intro`（最大 5000，可为空）。成功：`{ok:true}`。错误：403、404。

### `POST /api/class/set-admin` — 授予/取消班管（创建者或超管）

请求：`classId`、`userId`、`isAdmin:boolean`。管理员最多 10 人；不可取消班级创建者的管理员权限。成功：`{ok:true,message}`。错误：403、404、409。

### `POST /api/class/transfer` — 转让班级创建者（创建者）

请求：`classId`、`userId`（目标必须是本班成员且不能是本人）。新创建者自动成为管理员。此接口不允许超管代替创建者转让。成功：`{ok:true,message}`。错误：400、403、404。

### `POST /api/class/dissolve` — 申请解散班级（创建者）

请求：`classId`、`reason`（必填，最大 300）。一个班级同时只能有一份待审解散申请；提交后通知所有超管。成功：`{ok:true,message}`。错误：400、403、404、409。

### `GET /api/admin/dissolve-applications` — 解散申请列表（超管）

响应：`{applications:[{id,status,createdAt,classId,className,reason,applicantName,userId}]}`，按时间降序，包含全部状态。错误：403。

### `POST /api/admin/review-dissolve` — 审核解散申请（超管）

请求：`id`、`action:"approve"|"reject"`。批准会：通知成员与访客、删除班级、物理移除该班所有帖子记录，并删除相关加入/访问/邀请申请；上传文件不会从磁盘删除。拒绝会通知申请人。成功：`{ok:true,message}`。错误：400、403、404、409。

### `POST /api/class/nickname` — 修改班级群昵称（登录，条件权限）

请求：`classId`、`userId`、`nickname`（最大 20；空值表示恢复默认）。本人可改自己；普通班管只能改非管理员且非创建者；创建者和超管可改任何成员。成功：`{ok:true,message}`。错误：403、404。

### `POST /api/class/kick-member` — 移除班级成员（班管）

请求：`classId`、`userId`。创建者不能被移除；普通班管不能移除其他管理员，创建者和超管可以。移除后通知目标用户。成功：`{ok:true,message}`。错误：403、404。

## 5. 班级访客

### `POST /api/visit/apply` — 申请访问班级（登录）

请求：`classId`、`message`（最大 300，可为空）。成员、已有访问权或已有待审申请时拒绝。成功：`{ok:true,message}`。错误：404、409。

### `POST /api/visit/review` — 审核访问申请（班管）

请求：`id`、`action:"approve"|"reject"`；批准时可传 `longTerm:boolean`。批准后立即授予访问权，不需要申请者二次确认。成功：`{ok:true,message}`。错误：400、403、404、409。

### `POST /api/visit/leave` — 临时访客离开（登录）

请求：`classId`。临时访客的访问记录被移除并写日志；长期访客或非访客为幂等成功。成功：`{ok:true}`。错误：404。

### `GET /api/users/search?classId={id}&name={keyword}` — 搜索邀请对象（班管）

`name` 最大 20；空值返回空数组。最多返回 10 个昵称/注册名匹配、且尚非成员或访客的用户：

```json
{"users":[{"id":"u...","name":"展示名","invited":false,"classes":["班级名"]}]}
```

错误：403、404。

### `POST /api/visitor/invite` — 邀请长期访客（班管）

请求：`classId`、`userId`。目标需存在，且不是成员、访客，也没有待响应邀请。成功：`{ok:true,message}`。错误：403、404、409。

### `POST /api/visitor/invite/respond` — 回应长期访客邀请（受邀用户）

请求：`id`、`action:"accept"|"decline"`。接受后获得长期访客权限。成功：`{ok:true,message}`。错误：400、403、404、409。

### `POST /api/visitor/set-longterm` — 调整长期属性（班管）

请求：`classId`、`userId`、`longTerm:boolean`。目标必须已在访客列表，且状态确有变化。取消长期属性后仍保留临时访问记录。成功：`{ok:true,message}`。错误：403、404、409。

### `POST /api/visitor/kick` — 移除访客（班级创建者）

请求：`classId`、`userId`。只有班级创建者可操作；超管不会自动绕过此限制。成功：`{ok:true,message}`。错误：400 目标同时是成员；403；404。

## 6. 帖子、评论与收藏

帖子可见性规则：作者和超管始终可见；`visibility.mode=include` 时仅名单内用户可见，`exclude` 时名单内用户不可见；随后还要满足班级访问、社区成员或同年级条件。

### `GET /api/posts` — 帖子流（登录，条件权限）

查询参数：

| 参数 | 说明 |
|---|---|
| `scope` | `class`、`grade` 或 `forum`；其他值按 `class`。 |
| `classId` | 班级流必填；成员、访客或超管可读。 |
| `forumId` | 社区流必填；社区成员或超管可读。 |
| `grade` | 仅超管读取年级流且自身无法确定年级时使用。 |

响应：`{posts:Post[]}`，过滤已删除及当前用户不可见的帖子，按创建时间降序，不分页。错误：403、404。

### `GET /api/posts/favorites` — 我的收藏（登录）

响应：`{posts:Post[]}`，只返回尚未删除且当前仍可见的收藏帖子，按时间降序，不分页。

### `POST /api/posts` — 发布帖子（成员/社区成员/有年级身份）

请求：

| 字段 | 类型 | 约束 |
|---|---|---|
| `scope` | string | `class`、`grade`、`forum`；其他值按 `class`。 |
| `classId` | string | 班级帖必填，发布者必须是正式成员。 |
| `forumId` | string | 社区帖必填，发布者必须已加入。 |
| `text` | string | 最大 2000；可为空，但此时必须有媒体。 |
| `media` | Media[] | 最多 9 个；只保留 `/uploads/` 地址；type 非 `video` 时按 `image`。 |
| `visibility` | object | 班级/年级帖可用；`{mode:"all|include|exclude",userIds:string[]}`，名单最多 100 个有效用户。社区帖忽略此字段。 |

成功：`{ok:true,post:Post}`。错误：400 空帖/选择性可见名单为空；403；404。

### `POST /api/posts/like` — 点赞切换（可见帖子）

请求：`id`。成功：`{ok:true,liked:boolean,likeCount:number}`。错误：403、404。

### `POST /api/posts/favorite` — 收藏切换（可见帖子）

请求：`id`。成功：`{ok:true,favorited:boolean}`。错误：403、404。

### `POST /api/posts/delete` — 删除帖子（作者/内容版主）

请求：`id`、`reason`（版主删除原因，最大 200）。作者可删自己的任意帖子；班级管理员可删本班帖子；社区发起者可删本社区帖子；超管不能通过该接口删除他人年级/社区帖子，应使用管理接口。采用软删除并在版主删除时通知作者。成功：`{ok:true,message}`。错误：403、404。

### `POST /api/posts/comment` — 评论或回复（可见帖子）

请求：`id`、`text`（最大 300）、`media`（最多 3 张本站图片）、`replyTo`（可选，被回复评论 ID）。文字和图片至少有一项。回复会通知目标评论作者；普通评论会通知帖子作者。成功：`{ok:true}`。错误：400、403、404。

### `POST /api/posts/comment/delete` — 删除评论（条件权限）

请求：`id`（帖子 ID）、`commentId`。评论作者、帖子作者、相应班级管理员/社区发起者或超管可删除。成功：`{ok:true,message}`。错误：403、404。

### `GET /api/posts/audience` — 可见范围候选用户（登录）

查询：`scope=class&classId={id}` 时返回该班全部成员；其他 scope 返回当前用户年级下、所有已建班级的去重成员。本人会被排除。响应：`{users:[{id,name}]}`。错误：404 班级不存在；403 无法确定年级。

> 当前实现对 `scope=class` 未检查请求者是否属于或能访问该班级，这是一个成员枚举风险，见安全审计。

## 7. 校园社区与发现

### `GET /api/forums?search={keyword}` — 社区列表（登录）

`search` 最大 30，对标题和描述做区分大小写的子串匹配。响应：

```json
{"forums":[{
  "id":"fo...","title":"...","desc":"...","creatorName":"...",
  "memberCount":1,"postCount":0,"joined":true,"isCreator":true,"createdAt":0
}]}
```

按创建时间降序，不分页。

### `POST /api/forums` — 创建社区（登录）

请求：`title`（必填，最大 30）、`desc`（最大 200）。标题全等时不可重复；创建者自动成为首位成员。成功：`{ok:true,id,message}`。错误：400、409。

### `POST /api/forums/join` — 加入社区（登录）

请求：`id`。无需审核。成功：`{ok:true,message}`。错误：404、409 已加入。

### `GET /api/forum?id={forumId}` — 社区详情（登录）

响应：

```json
{
  "id":"fo...","title":"...","desc":"...","creatorName":"...","memberCount":1,
  "members":[{"userId":"u...","name":"注册昵称","nickname":"...","avatar":"...","isCreator":true}],
  "joined":true,"isCreator":true,"isSuper":false,"createdAt":0
}
```

非成员且非超管时 `members` 为 `null`，其余基础信息仍公开给所有登录用户。错误：404。

### `POST /api/forums/kick` — 移除社区成员（社区发起者/超管）

请求：`id`（社区 ID）、`userId`。不能移除发起者。目标被移出并收到通知，但可以重新加入。成功：`{ok:true,message}`。错误：400、403、404。

### `POST /api/forums/delete` — 解散自己的社区（社区发起者/超管）

请求：`id`。删除社区及其全部帖子记录，并通知除操作者外的成员。上传文件不会从磁盘删除。成功：`{ok:true,message}`。错误：403、404。

### `POST /api/admin/forums/delete` — 后台解散社区（超管）

请求：`id`。删除社区及其全部帖子记录；若发起者不是操作者，则通知发起者。成功：`{ok:true,message}`。错误：403、404。

### `GET /api/discover` — 全站用户筛选（登录）

所有查询参数均可选，结果最多 100 条，不分页：

| 参数 | 约束与匹配方式 |
|---|---|
| `grade` | 最大 10；形如 `2025` 会归一化为 `25`；精确匹配班级届数。 |
| `gender` | 最大 10；与主页值精确匹配。 |
| `university` | 最大 40；教育经历学校名，不区分大小写子串匹配。 |
| `major` | 最大 40；教育经历专业，不区分大小写子串匹配。 |
| `tag` | 最大 30；标签不区分大小写子串匹配。 |
| `forumId` | 最大 40；筛选指定社区成员。 |

响应：`{users:[{id,name,classLabel,nickname,avatar,gender,education:[{school,major,year}],occupation,tags}],total}`。

## 8. 班级相册

### `POST /api/album/create` — 创建相册（班管）

请求：`classId`、`title`（必填，最大 30）、`desc`（最大 200）。成功：`{ok:true,message}`。错误：400、403、404。

### `POST /api/album/update` — 编辑相册（班管）

请求：`classId`、`albumId`、`title`（必填，最大 30）、`desc`（最大 200）。成功：`{ok:true,message}`。错误：400、403、404。

### `POST /api/album/delete` — 删除相册（班管）

请求：`classId`、`albumId`。删除相册及数据库中的项目引用，不删除磁盘文件。若 `albumId` 不存在，当前实现仍返回成功。成功：`{ok:true,message}`。错误：403、404 班级不存在。

### `POST /api/album/upload` — 登记相册媒体（班级成员）

该接口不接收文件本体；应先调用 `/api/upload`，再提交：`classId`、`albumId`、`url`（必须以 `/uploads/` 开头）、`type:"image"|"video"`、`caption`（最大 100）。成功：`{ok:true}`。错误：400、403、404。

### `POST /api/album/item/update` — 编辑媒体说明（上传者/班管）

请求：`classId`、`albumId`、`itemId`、`caption`（最大 100）。成功：`{ok:true,message}`。错误：403、404。

### `POST /api/album/item/delete` — 删除相册项目（上传者/班管）

请求：`classId`、`albumId`、`itemId`。仅删除数据库引用，不删除磁盘文件。成功：`{ok:true,message}`。错误：403、404。

## 9. 通知与 Web Push

### `GET /api/notifications` — 我的通知（登录）

返回发给当前用户和 `userId="all"` 的通知，按时间降序，最多 50 条：

```json
{"notifications":[{
  "id":"n...","type":"announce | violation | mention | notice | reply | access | dm",
  "title":"...","content":"...","link":"","createdAt":0,"read":false
}],"unread":1}
```

`unread` 只统计本次最多 50 条结果中的未读数。

### `POST /api/notifications/read` — 全部标为已读（登录）

无请求字段。把当前可见的全部通知（不限 50 条）标记为已读。成功：`{ok:true}`。

### `GET /api/push/vapid-public` — VAPID 公钥（登录）

成功：`{key:"base64url 公钥"}`。错误：503 当前 Node.js/密钥状态不支持推送。

### `POST /api/push/subscribe` — 登记推送订阅（登录）

请求：

```json
{
  "subscription": {
    "endpoint": "https://push-service.example/...",
    "keys": {"p256dh":"...","auth":"..."}
  }
}
```

`endpoint` 必须以 `https://` 开头且不超过 500 字符。若端点已存在，将其归属改为当前用户；否则创建记录。成功：`{ok:true}`。错误：400。

### `POST /api/push/unsubscribe` — 取消推送订阅（登录）

请求：`endpoint`。只删除该端点属于当前用户的订阅；不存在时也成功。成功：`{ok:true}`。

### `GET /api/push/status` — 推送状态（登录）

响应：`{enabled:boolean,supported:boolean}`。`enabled` 表示当前账号至少有一条订阅，`supported` 表示服务端有可用 VAPID 公钥。

## 10. 管理后台、开发者与更新日志

### `GET /api/admin/posts` — 后台帖子列表（超管）

只返回年级帖和社区帖，包含软删除记录，按时间降序，不分页：`{posts:Post[]}`。每个 `Post` 额外有 `scopeLabel`。错误：403。

### `POST /api/admin/posts/delete` — 后台删除帖子（超管）

请求：`id`、`reason`（最大 200，可为空，空时使用默认违规原因）。仅允许年级/社区帖子，不允许班级帖；软删除并通知作者。成功：`{ok:true,message}`。错误：403、404、409 已删除。

### `POST /api/admin/notify` — 全站通知（超管）

请求：`title`（必填，最大 50）、`content`（必填，最大 1000）。创建 `userId="all"` 的站内通知并向全部订阅用户发送 Push。成功：`{ok:true,message}`。错误：400、403。

### `POST /api/admin/notify/user` — 单用户通知（超管）

请求：`userId`、`title`（必填，最大 50）、`content`（必填，最大 1000）。创建站内通知并 Push。成功：`{ok:true,message}`。错误：400、403、404。

### `GET /api/developers` — 开发者团队（登录）

返回所有超级管理员：`{developers:[{id,name,classLabel,nickname,avatar,signature}]}`。

### `GET /api/changelog` — 版本更新公告（登录）

响应：`{text,updatedAt,updatedBy}`。尚未设置时分别为空字符串、0、空字符串。

### `POST /api/changelog` — 编辑版本公告（超管）

请求：`text`（最大 5000，可为空）。成功：`{ok:true,message}`。错误：403。

### `GET /api/admin/users?name={keyword}` — 用户名录（超管）

可选 `name` 最大 20，同时搜索展示名/注册名、真实姓名和班级标签。响应：

```json
{"total":100,"users":[{
  "id":"u...","name":"展示名","realName":"真实姓名","classLabel":"...","role":"user | super",
  "createdAt":0,"classes":["..."],"isCreator":false,"postCount":0
}]}
```

`total` 是全站用户总数，不是筛选结果数；列表按注册时间降序、不分页。错误：403。

### `POST /api/admin/users/delete` — 注销用户（超管）

请求：`userId`。不能注销超管；班级创建者必须先转让身份。操作会删除用户、会话、主页、班级成员/访客关系、社区成员关系、相关申请、个人通知和他人在“特别关心”中的引用。该用户的帖子、评论与私信保留，并显示为已注销用户。成功：`{ok:true,message}`。错误：403、404、409。

## 11. 班级群聊与私信

### `GET /api/chat?classId={id}&after={timestamp}` — 班级群聊（成员/超管）

- `after` 为可选毫秒时间戳；有效时返回 `m.at > after` 的全部消息。
- 未传或转换为 0 时返回最近 100 条。

响应：

```json
{
  "muted":false,
  "announcement":{"text":"...","by":"u...","at":0},
  "messages":[{
    "id":"cm...","userId":"u...","author":"注册昵称","avatar":"...","nickname":"群昵称或主页昵称",
    "text":"...","mentions":["u...","all"],"mine":false,"at":0
  }]
}
```

`announcement` 可为 `null`。错误：403、404。

### `POST /api/chat` — 发送群消息（班级成员）

请求：`classId`、`text`（必填，最大 500）、`mentions:string[]`（最多保留 20 个有效成员 ID；`all` 仅班管可用）。班级只保留最近 500 条消息；@ 会创建通知。成功：`{ok:true}`。错误：400、403、404。

### `POST /api/chat/announcement` — 发布群公告（班管）

请求：`classId`、`text`（必填，最大 500）。覆盖旧公告并通知除操作者外的全体成员。成功：`{ok:true,message}`。错误：400、403、404。

### `POST /api/chat/mute` — 群免打扰（登录）

请求：`classId`、`muted:boolean`。成功：`{ok:true,muted,message}`。当前实现不要求调用者是该班成员。错误：404。

### `GET /api/dm?userId={id}&after={timestamp}` — 私信会话（登录）

目标不能是本人。传 `after` 时返回其后的全部消息，否则返回会话最近 50 条：

```json
{
  "other":{"id":"u...","name":"展示名","avatar":"...","blocked":false},
  "messages":[{"id":"dm...","mine":true,"text":"...","media":[],"at":0}]
}
```

`other.blocked` 表示对方当前关闭私信，但历史会话仍可读取。错误：400、404。

### `POST /api/dm` — 发送私信（登录）

请求：`toId`、`text`（最大 500）、`media`（最多 3 个本站图片/视频）。文字和媒体至少有一项；目标不能是本人，且对方不能启用 `privacy.dm`。全站私信只保留最近 10,000 条。若同一发送者已有一条对方未读的私信通知，则不重复创建通知。成功：`{ok:true}`。错误：400、403、404。

## 12. 用户搜索、特别关心与轮询

### `GET /api/users/find?name={keyword}` — 搜索用户（登录）

昵称或注册名子串匹配；关键词最大 20，空值返回空数组，最多 10 条：

```json
{"users":[{"id":"u...","name":"展示名","nickname":"...","avatar":"...","privateProfile":false,"classes":["..."]}]}
```

注意：`privateProfile` 是旧字段，新的主页私密状态主要存于 `profile.visibility`，因此该值可能不准确。

### `POST /api/care` — 特别关心切换（登录）

请求：`userId`、`on:boolean`。不能关心自己。成功：`{ok:true,cared:boolean,message}`。错误：400、404。

### `GET /api/cares` — 特别关心列表（登录）

响应：`{cares:[{id,name,nickname,avatar}]}`。这里的 `name` 是注册昵称，不是统一的 `displayName`。

### `GET /api/poll?after={timestamp}` — 轮询新消息（登录）

`after` 转为数字；无效或 0 时默认为当前时间前 60 秒。响应：

```json
{
  "now":0,
  "chat":[{"classId":"c...","className":"...","author":"...","text":"最多60字","at":0}],
  "caredPosts":[{"id":"p...","author":"...","text":"最多60字","at":0}]
}
```

群消息只聚合当前用户所在且未免打扰的班级、排除本人消息；特别关心帖子还需当前用户可见。两类结果各最多返回最后 20 条。

## 13. 反馈与举报

### `POST /api/feedback` — 提交反馈/举报（登录）

请求：

| 字段 | 类型 | 约束 |
|---|---|---|
| `kind` | string | `report` 表示举报；其他值按 `feedback`。 |
| `text` | string | 必填，最大 1000。 |
| `target` | string | 最大 100；举报时必填。 |
| `screenshot` | string | 最大 200；非空时必须以 `/uploads/` 开头。 |

提交后通知所有超管。成功：`{ok:true,message}`。错误：400。

### `GET /api/feedback/mine` — 我的反馈（登录）

响应：`{feedback:[{id,kind,target,text,screenshot,status,reply,createdAt,repliedAt}]}`，按时间降序，不分页。`status` 为 `open | replied`。

### `GET /api/admin/feedback` — 全部反馈（超管）

响应：`{feedback:[{id,author,kind,target,text,screenshot,status,reply,createdAt,repliedAt}]}`，按时间降序，不分页。错误：403。

### `POST /api/admin/feedback/reply` — 回复反馈（超管）

请求：`id`、`reply`（必填，最大 1000）。可重复覆盖之前的回复；更新状态和时间并通知提交者。成功：`{ok:true,message}`。错误：400、403、404。

## 14. 用户主页与隐私

主页整体可见性 `visibility`：

- `all`：所有登录用户可访问。
- `class`：默认；与目标同班的成员，或拥有该班访问权的访客可访问。
- `private`：仅本人、超管和 `allowList` 中批准的用户可访问。
- `allowList` 的批准会绕过 `class/private` 整体限制，但字段级隐私仍然生效。

### `GET /api/profile?userId={id}` — 查看主页（登录，受隐私控制）

成功响应：

```json
{
  "user": {},
  "isSelf": false,
  "caredByMe": false,
  "accessRequested": false,
  "memberships":[{"classId":"c...","className":"...","isAdmin":false,"position":"..."}],
  "forums":[{"id":"fo...","title":"...","memberCount":1}],
  "forumsPrivate":false,
  "profile":{
    "nickname":"...","avatar":"...","signature":"...","tags":[],"theme":"classic","banner":"...",
    "gender":"male | female | 空字符串","occupation":"...",
    "education":[{"school":"...","major":"...","year":"..."}],
    "sections":[{"title":"...","content":"..."}],
    "photos":["/uploads/..."],"spacePrivate":false,
    "contacts":{"phone":"","qq":"","wechat":"","email":""},
    "visibility":"class | all | private",
    "privacy":{"contact":false,"birthday":false,"space":false,"forums":false,"dm":false}
  }
}
```

- `privacy.space` 对他人隐藏 `occupation`、`education`、`sections`、`photos`。
- `privacy.contact` 对他人把 `contacts` 设为 `null`。
- `privacy.forums` 对他人把 `forums` 设为空数组。
- 本人和超管不受字段级隐藏影响。
- 整体主页拒绝时返回 `403 {error,blocked:true}`；用户不存在返回 404。

### `POST /api/profile/request-access` — 申请主页访问权（登录）

请求：`userId`。不能申请本人、重复申请，或申请已经在 allowList 中的用户。提交后通知目标。成功：`{ok:true,message}`。错误：400、404、409。

### `POST /api/profile/access/review` — 审核主页访问申请（被申请人）

请求：`id`、`action:"approve"|"reject"`。批准会把申请人加入当前用户主页的 `allowList`；拒绝不会加入。两种结果均通知申请人。成功：`{ok:true,message}`。错误：400、403、404、409。

### `GET /api/profile/access/list` — 主页访问申请列表（登录）

响应：

```json
{
  "incoming":[{"id":"ar...","name":"...","classLabel":"...","status":"pending | approved | rejected","createdAt":0}],
  "outgoing":[{"id":"ar...","name":"...","status":"pending | approved | rejected","createdAt":0}]
}
```

两类列表均按时间降序，不分页。

### `POST /api/privacy` — 保存隐私设置（登录）

请求：

```json
{
  "visibility":"class | all | private",
  "privacy":{"contact":true,"birthday":true,"space":true,"forums":true,"dm":true}
}
```

非法 `visibility` 会被忽略；`privacy` 未提供的子字段全部写为 `false`，因此应始终提交完整对象。成功：`{ok:true,message}`。

### `POST /api/profile` — 编辑自己的主页（登录）

这是整体覆盖式更新；未提交的数组和联系方式会被重置为空。请求字段：

| 字段 | 类型 | 约束 |
|---|---|---|
| `nickname` | string | 最大 20。 |
| `avatar` | string | 最大 200；`/uploads/` 开头视为图片，否则最多保留 8 字符（用于表情）。 |
| `signature` | string | 最大 100。 |
| `theme` | string | 最大 20；空值变为 `classic`。 |
| `tags` | string[] | 最多 12 个，每个最大 16。 |
| `sections` | object[] | 最多 20 个；`title` 最大 30，`content` 最大 2000；全空项删除。 |
| `photos` | string[] | 最多 6 个，只保留 `/uploads/` 地址，每项最大 200。 |
| `contacts` | object | `phone` 30、`qq` 20、`wechat` 30、`email` 60。 |
| `gender` | string | 仅 `male`、`female`，其他值写为空。 |
| `occupation` | string | 最大 40。 |
| `education` | object[] | 最多 5 项；`school`/`major` 最大 40，`year` 最大 10；学校和专业全空的项删除。 |
| `banner` | string | 最大 200，必须为 `/uploads/` 地址，否则写为空。 |
| `privateProfile` | boolean | 兼容字段；`true` 把整体可见性改成 `private`，`false` 保持现有可见性或默认 `class`。 |

成功：`{ok:true,message}`。

## 15. 文件上传与静态资源

### `POST /api/upload?kind={image|video}&ext={extension}` — 上传单个文件（登录）

请求体必须是原始文件二进制。不要使用 JSON 或 multipart 包装。例如：

```bash
curl -X POST "http://localhost:3000/api/upload?kind=image&ext=png" \
  -H "Authorization: Bearer $TOKEN" \
  --data-binary "@avatar.png"
```

规则：

| kind | 允许的 ext | 大小上限 | 魔数识别 |
|---|---|---:|---|
| `image`（默认） | `jpg,jpeg,png,gif,webp` | 20 MiB | JPEG、PNG、GIF、WebP。 |
| `video` | `mp4,mov,webm,m4v` | 200 MiB | MP4/MOV/M4V 的 `ftyp`、WebM。 |

- 未允许的扩展名被回退为图片 `jpg` 或视频 `mp4`，不会直接报错。
- 每用户每滚动一小时最多成功上传 30 个文件；计数只在内存中，重启清零。
- 服务端会检查文件头所属大类是否和 `kind` 一致，但不会验证同类中的具体扩展名是否匹配。

成功：`{ok:true,url:"/uploads/m....ext",type:"image|video"}`。错误：400 内容类型不符；401；413 超限；429 频率超限；500 写盘失败。

### 静态资源

| 路径 | 行为 |
|---|---|
| `/` | 返回 `public/index.html`。 |
| `/<path>` | 从 `public/` 读取；只接受 GET。 |
| `/uploads/<file>` | 从 `uploads/` 读取。 |
| `/.well-known/assetlinks.json` | `public/assetlinks.json` 存在时返回，供 Android TWA 使用。 |

HTML 响应设置 CSP；HTML/JS/CSS 使用 `no-cache`，图片缓存 7 天。MP4/MOV/M4V/WebM 支持单段 `Range`，有效范围返回 206，无效范围返回 416。

## 16. 数据模型与持久化行为

`db.json` 顶层集合：

| 字段 | 说明 |
|---|---|
| `users` | 用户、密码盐与二次哈希、角色、班级标签、关心列表、群免打扰列表。 |
| `sessions` | Token 到 `{userId,createdAt}` 的映射。 |
| `classes` | 班级、成员、访客、日志、相册、群聊与公告。 |
| `createApplications` / `dissolveApplications` | 建班和解散申请。 |
| `joinApplications` / `visitApplications` / `inviteApplications` | 加入、访问、长期访客邀请申请。 |
| `posts` | 帖子、可见范围、点赞、收藏与评论。 |
| `notifications` | 个人/全站通知及 `readBy` 用户数组。 |
| `feedback` | 反馈、举报及回复。 |
| `forums` | 社区及成员 ID。 |
| `accessRequests` | 主页访问申请。 |
| `dms` | 私信。 |
| `changelog` | 单份版本公告。 |
| `pushSubscriptions` / `vapid` | Push 订阅与私有 VAPID JWK。 |
| `profiles` | 用户主页和隐私设置，以用户 ID 为键。 |

启动时会补齐旧数据缺失的集合/字段并立即排队保存。保存时先写 `data/db.json.tmp`，再重命名覆盖主文件；进程内写操作通过 Promise 队列串行化。API 通常在保存真正落盘前就已响应。

## 17. 实现审计与改进优先级

### 严重

1. **源码内置初始超级管理员密码。** `seedSuperAdmin()` 使用硬编码账号和固定密码生成首个超管；任何拿到源码的人都能尝试登录。应立即移除固定凭据，改为首次启动环境变量/一次性初始化流程，并轮换已有部署密码。
2. **密码派生强度不足。** 当前只是“客户端 SHA-256 后，服务端加盐再 SHA-256”，不是抗 GPU 暴力破解的密码 KDF。应改用 Argon2id、scrypt 或 bcrypt；迁移期可在成功登录后升级哈希。
3. **会话永久有效且明文落盘。** Token 没有过期、轮换、设备撤销或最后活动时间校验。应保存 Token 摘要并加入绝对/空闲过期策略。
4. **隐私规则可被发现接口绕过。** `/api/discover` 不检查主页整体可见性或 `privacy.space`，会直接返回教育、职业、标签；`/api/posts/audience?scope=class` 未验证调用者对班级的访问权，可枚举班级成员。

### 高

5. **没有登录/注册限流。** 仅上传有限流，凭据接口可被暴力尝试。应按 IP、账号和设备维度限速并记录异常。
6. **JSON 单文件不适合并发或多实例。** 所有数据常驻内存；跨进程没有锁，服务崩溃可能丢失尚未落盘的最后操作，数据量增长后读取、筛选和整库序列化都会退化。建议迁移到带事务和索引的数据库。
7. **上传文件缺乏生命周期管理。** 删除帖子、相册、社区、班级或账号不会删除磁盘文件，会形成孤儿文件；上传成功后也无需绑定业务对象。应增加引用计数/定期清理及隔离的待确认区。
8. **维护锁不能封禁已有会话。** `lockdown.json` 只在注册、登录时检查；维护开始前拿到 Token 的非白名单用户仍可使用全部已登录 API。

### 中

9. **列表普遍无分页。** 帖子、用户、反馈、申请等接口可一次返回全量数据，最终会造成大响应和内存压力。
10. **接口语义与校验不一致。** 大量创建/删除返回 200 并使用 POST；`album/delete` 对不存在的相册也成功；`chat/mute` 不校验成员身份；`users/find.privateProfile` 仍读取旧字段。
11. **上传扩展名与实际格式只校验大类。** 例如 PNG 内容可保存为 `.jpg` 并以 JPEG MIME 返回。应由服务端根据魔数决定扩展名和 MIME。
12. **静态路径边界判断使用字符串前缀。** `filePath.indexOf(baseDir) === 0` 不如 `path.relative()` 的目录边界检查可靠；`decodeURIComponent()` 也应捕获异常，避免畸形 URL 造成未处理异常。
13. **HEAD 实际不可达。** `serveMedia()` 虽实现 HEAD 分支，但顶层只允许非 API 的 GET，因此 HEAD 会提前返回 405。
14. **缺少统一服务端异常边界与审计日志。** 路由同步异常可能逃出 Promise 回调；敏感管理操作没有不可抵赖的持久审计记录。

## 18. 接入示例

登录并读取当前用户：

```bash
curl -X POST "http://localhost:3000/api/login" \
  -H "Content-Type: application/json" \
  -d '{"name":"张三","grade":"25","classNum":"7","passwordHash":"<64位SHA-256>"}'

curl "http://localhost:3000/api/me" \
  -H "Authorization: Bearer <token>"
```

发布班级帖子：

```bash
curl -X POST "http://localhost:3000/api/posts" \
  -H "Authorization: Bearer <token>" \
  -H "Content-Type: application/json" \
  -d '{
    "scope":"class",
    "classId":"c123",
    "text":"大家好",
    "media":[],
    "visibility":{"mode":"all","userIds":[]}
  }'
```

