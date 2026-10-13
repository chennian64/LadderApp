// 界面语言中枢：偏好读写（QSettings ui/language）、系统语言回退、
// 按当前语言安装 .qm 翻译器。
// 启动顺序要求：QApplication 构造 + org/app 名注册之后、任何界面构造之前
// 调用 InstallAppTranslators()（main.cpp 里紧跟 setApplicationName）。
// 语言切换为"重启生效"口径（与 CODESYS 一致）：选项页改偏好 → 写 QSettings，
// 下次启动由这里重新解析安装。
#ifndef LADDERAPP_APPLANGUAGE_H
#define LADDERAPP_APPLANGUAGE_H

#include <QString>

namespace ladderapp {

// 偏好三态：Auto＝跟随系统 / 简体中文 / English（英文名不进翻译，
// 两种界面语言下都显示 "English"）。
enum class UiLanguage { Auto, Chinese, English };

// 偏好码（QSettings 存储值）："auto" / "zh" / "en"。
QString UiLanguagePrefCode();                    // = UiLanguagePref() 的码
UiLanguage UiLanguagePrefFromCode(const QString& code);
UiLanguage UiLanguagePref();                     // 读偏好（缺省 Auto）
void SetUiLanguagePref(UiLanguage pref);         // 写偏好（重启后生效）

// 偏好 → 最终生效语言码（"zh" / "en"）；Auto 按系统语言（zh* → zh，其余 → en）。
QString ResolveLanguageCode(UiLanguage pref);
QString ResolvedLanguageCode();                  // = Resolve(pref)

// 安装翻译器（进程内只装一次；重启切换，不做运行时换装）。
// 返回实际加载的 qm 路径；空 = 资源缺失（退回源码串，混合显示属预期故障态）。
QString InstallAppTranslators();

} // namespace ladderapp

#endif // LADDERAPP_APPLANGUAGE_H
