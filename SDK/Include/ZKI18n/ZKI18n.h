#pragma once

#include "zki18n_global.h"
#include <QString>
#include <QStringList>

class QApplication;

namespace ZKI18n
{
/** 本期支持的应用界面语言（与 ZKSettingService::language 键对齐）。 */
enum class Language
{
	Chinese = 0,
	English = 1,
};

ZKI18N_EXPORT QString languageTag(Language language);
ZKI18N_EXPORT Language languageFromTag(const QString& tag);
ZKI18N_EXPORT QStringList supportedLanguageTags();

/** 将语言标签规范为 zh-CN 或 en-US。 */
ZKI18N_EXPORT QString normalizeLanguageTag(const QString& tag);

/** 当前已安装到 QApplication 的语言标签；未安装翻译时返回 zh-CN。 */
ZKI18N_EXPORT QString currentLanguageTag();

/**
 * 按语言标签安装平台翻译（zkplatform_*.qm）。
 * @return 是否至少加载过一个 .qm（英文）或确认为中文源语言。
 */
ZKI18N_EXPORT bool installTranslators(const QString& languageTag);

/** 切换语言并向所有顶层控件发送 QEvent::LanguageChange。 */
ZKI18N_EXPORT bool switchLanguage(const QString& languageTag);
ZKI18N_EXPORT bool switchLanguage(Language language);

/** 翻译文件搜索目录（构建输出目录下的 translations/）。 */
ZKI18N_EXPORT QStringList translatorSearchPaths();

} // namespace ZKI18n
