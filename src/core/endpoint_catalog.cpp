#include "alumni/core/endpoint_catalog.hpp"

#include <array>

namespace alumni::core {
// 匿名命名空间使其中的名字只在本翻译单元（本 .cpp 编译出的目标文件）内可见，
// 避免把实现细节暴露为可供其他文件依赖的全局符号。
namespace {

// using enum 是 C++20 特性。引入枚举成员后，下面可写 post、authenticated，
// 无需在 90 条数据中反复写 Access:: / HttpMethod::，同时仍保留强类型枚举的检查。
using enum Access;
using enum HttpMethod;

// API 目录是“协议清单”：集中保存路径、方法、权限级别、模块和用途。
// 应用启动时会遍历它注册路由，测试和后续文档生成也可以复用同一份元数据。
//
// constexpr 要求数组可在编译期构造；std::array 则提供固定长度、可连续遍历的容器。
// 此处省略了 std::array 的元素类型和长度，编译器会根据初始化项推导它们（类模板实参推导）。
// EndpointSpec 内的 string_view 均指向字符串字面量，而字面量具有整个程序的生命周期。
constexpr std::array endpoints{
    // Account and identity (8)
    EndpointSpec{post, "/api/register", public_access, "account", "注册"},
    EndpointSpec{post, "/api/login", public_access, "account", "登录"},
    EndpointSpec{post, "/api/logout", authenticated, "account", "退出"},
    EndpointSpec{get, "/api/me", authenticated, "account", "当前会话状态"},
    EndpointSpec{post, "/api/user/change-class", authenticated, "account", "修改注册班级"},
    EndpointSpec{post, "/api/user/confirm-realname", authenticated, "account", "补充实名"},
    EndpointSpec{post, "/api/user/nickname", authenticated, "account", "修改站内昵称"},
    EndpointSpec{post, "/api/user/profile-setup", authenticated, "account", "完成主页引导"},

    // Classes and applications (15)
    EndpointSpec{post, "/api/create-class", authenticated, "class", "申请创建班级"},
    EndpointSpec{get, "/api/admin/create-applications", super_admin, "class", "建班申请列表"},
    EndpointSpec{post, "/api/admin/review-create", super_admin, "class", "审核建班申请"},
    EndpointSpec{get, "/api/classes", authenticated, "class", "班级列表"},
    EndpointSpec{post, "/api/join-class", authenticated, "class", "申请加入班级"},
    EndpointSpec{get, "/api/class", conditional, "class", "班级主页"},
    EndpointSpec{post, "/api/class/review-join", class_admin, "class", "审核入班申请"},
    EndpointSpec{post, "/api/class/intro", class_admin, "class", "编辑班级介绍"},
    EndpointSpec{post, "/api/class/set-admin", creator, "class", "设置班级管理员"},
    EndpointSpec{post, "/api/class/transfer", creator, "class", "转让班级创建者"},
    EndpointSpec{post, "/api/class/dissolve", creator, "class", "申请解散班级"},
    EndpointSpec{get, "/api/admin/dissolve-applications", super_admin, "class", "解散申请列表"},
    EndpointSpec{post, "/api/admin/review-dissolve", super_admin, "class", "审核解散申请"},
    EndpointSpec{post, "/api/class/nickname", conditional, "class", "修改班级群昵称"},
    EndpointSpec{post, "/api/class/kick-member", class_admin, "class", "移除班级成员"},

    // Visitors (8)
    EndpointSpec{post, "/api/visit/apply", authenticated, "visitor", "申请访问班级"},
    EndpointSpec{post, "/api/visit/review", class_admin, "visitor", "审核访问申请"},
    EndpointSpec{post, "/api/visit/leave", authenticated, "visitor", "临时访客离开"},
    EndpointSpec{get, "/api/users/search", class_admin, "visitor", "搜索邀请对象"},
    EndpointSpec{post, "/api/visitor/invite", class_admin, "visitor", "邀请长期访客"},
    EndpointSpec{post, "/api/visitor/invite/respond", authenticated, "visitor", "回应访客邀请"},
    EndpointSpec{post, "/api/visitor/set-longterm", class_admin, "visitor", "调整长期访客属性"},
    EndpointSpec{post, "/api/visitor/kick", creator, "visitor", "移除访客"},

    // Posts, comments and favorites (9)
    EndpointSpec{get, "/api/posts", conditional, "post", "帖子流"},
    EndpointSpec{get, "/api/posts/favorites", authenticated, "post", "我的收藏"},
    EndpointSpec{post, "/api/posts", conditional, "post", "发布帖子"},
    EndpointSpec{post, "/api/posts/like", conditional, "post", "切换点赞"},
    EndpointSpec{post, "/api/posts/favorite", conditional, "post", "切换收藏"},
    EndpointSpec{post, "/api/posts/delete", conditional, "post", "删除帖子"},
    EndpointSpec{post, "/api/posts/comment", conditional, "post", "评论或回复"},
    EndpointSpec{post, "/api/posts/comment/delete", conditional, "post", "删除评论"},
    EndpointSpec{get, "/api/posts/audience", authenticated, "post", "可见范围候选用户"},

    // Forums and discovery (7)
    EndpointSpec{get, "/api/forums", authenticated, "forum", "社区列表"},
    EndpointSpec{post, "/api/forums", authenticated, "forum", "创建社区"},
    EndpointSpec{post, "/api/forums/join", authenticated, "forum", "加入社区"},
    EndpointSpec{get, "/api/forum", authenticated, "forum", "社区详情"},
    EndpointSpec{post, "/api/forums/kick", creator, "forum", "移除社区成员"},
    EndpointSpec{post, "/api/forums/delete", creator, "forum", "解散自己的社区"},
    EndpointSpec{post, "/api/admin/forums/delete", super_admin, "forum", "后台解散社区"},
    EndpointSpec{get, "/api/discover", authenticated, "forum", "全站用户筛选"},

    // Albums (6)
    EndpointSpec{post, "/api/album/create", class_admin, "album", "创建相册"},
    EndpointSpec{post, "/api/album/update", class_admin, "album", "编辑相册"},
    EndpointSpec{post, "/api/album/delete", class_admin, "album", "删除相册"},
    EndpointSpec{post, "/api/album/upload", member, "album", "登记相册媒体"},
    EndpointSpec{post, "/api/album/item/update", conditional, "album", "编辑媒体说明"},
    EndpointSpec{post, "/api/album/item/delete", conditional, "album", "删除相册项目"},

    // Notifications and web push (6)
    EndpointSpec{get, "/api/notifications", authenticated, "notification", "我的通知"},
    EndpointSpec{post, "/api/notifications/read", authenticated, "notification", "全部标为已读"},
    EndpointSpec{get, "/api/push/vapid-public", authenticated, "push", "VAPID 公钥"},
    EndpointSpec{post, "/api/push/subscribe", authenticated, "push", "登记推送订阅"},
    EndpointSpec{post, "/api/push/unsubscribe", authenticated, "push", "取消推送订阅"},
    EndpointSpec{get, "/api/push/status", authenticated, "push", "推送状态"},

    // Administration and changelog (9)
    EndpointSpec{get, "/api/admin/posts", super_admin, "admin", "后台帖子列表"},
    EndpointSpec{post, "/api/admin/posts/delete", super_admin, "admin", "后台删除帖子"},
    EndpointSpec{post, "/api/admin/notify", super_admin, "admin", "全站通知"},
    EndpointSpec{post, "/api/admin/notify/user", super_admin, "admin", "单用户通知"},
    EndpointSpec{get, "/api/developers", authenticated, "system", "开发者团队"},
    EndpointSpec{get, "/api/changelog", authenticated, "system", "版本更新公告"},
    EndpointSpec{post, "/api/changelog", super_admin, "system", "编辑版本公告"},
    EndpointSpec{get, "/api/admin/users", super_admin, "admin", "用户名录"},
    EndpointSpec{post, "/api/admin/users/delete", super_admin, "admin", "注销用户"},

    // Chat and direct messages (6)
    EndpointSpec{get, "/api/chat", member, "messaging", "班级群聊"},
    EndpointSpec{post, "/api/chat", member, "messaging", "发送群消息"},
    EndpointSpec{post, "/api/chat/announcement", class_admin, "messaging", "发布群公告"},
    EndpointSpec{post, "/api/chat/mute", authenticated, "messaging", "群免打扰"},
    EndpointSpec{get, "/api/dm", authenticated, "messaging", "私信会话"},
    EndpointSpec{post, "/api/dm", authenticated, "messaging", "发送私信"},

    // Search, cares and polling (4)
    EndpointSpec{get, "/api/users/find", authenticated, "social", "搜索用户"},
    EndpointSpec{post, "/api/care", authenticated, "social", "特别关心切换"},
    EndpointSpec{get, "/api/cares", authenticated, "social", "特别关心列表"},
    EndpointSpec{get, "/api/poll", authenticated, "messaging", "轮询新消息"},

    // Feedback (4)
    EndpointSpec{post, "/api/feedback", authenticated, "feedback", "提交反馈或举报"},
    EndpointSpec{get, "/api/feedback/mine", authenticated, "feedback", "我的反馈"},
    EndpointSpec{get, "/api/admin/feedback", super_admin, "feedback", "全部反馈"},
    EndpointSpec{post, "/api/admin/feedback/reply", super_admin, "feedback", "回复反馈"},

    // Profiles and privacy (6)
    EndpointSpec{get, "/api/profile", conditional, "profile", "查看主页"},
    EndpointSpec{post, "/api/profile/request-access", authenticated, "profile", "申请主页访问权"},
    EndpointSpec{post, "/api/profile/access/review", authenticated, "profile", "审核主页访问申请"},
    EndpointSpec{get, "/api/profile/access/list", authenticated, "profile", "主页访问申请列表"},
    EndpointSpec{post, "/api/privacy", authenticated, "profile", "保存隐私设置"},
    EndpointSpec{post, "/api/profile", authenticated, "profile", "编辑自己的主页"},

    // Raw upload (1)
    EndpointSpec{post, "/api/upload", authenticated, "upload", "上传单个文件"},
};

// static_assert 在编译阶段校验不变量；若增删目录项却忘了同步基线，构建会直接失败。
// 与运行测试相比，它能更早暴露错误，但这里的 90 仍是阶段性协议基线，接口变更时应同步更新。
static_assert(endpoints.size() == 90, "API.md currently specifies exactly 90 endpoints");

}  // namespace

std::span<const EndpointSpec> endpoint_catalog() {
    // 从 std::array 构造 span 只会复制首地址和长度，不会复制 90 个 EndpointSpec。
    // const 元素类型阻止调用者借此修改这份全局协议清单。
    return endpoints;
}

}  // namespace alumni::core
