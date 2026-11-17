#include "sailgramshareplugin.h"

QList<SharingMethodInfo> SailgramPluginInfo::info() const
{
    SharingMethodInfo method;
    method.setDisplayName(QStringLiteral("Sailgram"));
    method.setSubtitle(QStringLiteral("Telegram"));
    method.setMethodId(QStringLiteral("sailgram-share"));
    method.setMethodIcon(QStringLiteral("/usr/share/icons/hicolor/86x86/apps/harbour-sailgram.png"));
    method.setShareUIPath(QStringLiteral("/usr/share/harbour-sailgram/sharing/SailgramShare.qml"));
    method.setCapabilities(QStringList()
                           << QStringLiteral("text/plain")
                           << QStringLiteral("text/x-url")
                           << QStringLiteral("text/*")
                           << QStringLiteral("image/*")
                           << QStringLiteral("video/*")
                           << QStringLiteral("audio/*")
                           << QStringLiteral("application/*"));
    method.setSupportsMultipleFiles(true);
    return QList<SharingMethodInfo>() << method;
}

void SailgramPluginInfo::query(const SharingContentHints &contentHints)
{
    Q_UNUSED(contentHints);
    emit infoReady();
}

void SailgramPluginInfo::cancelQuery()
{
}

SharingPluginInfoV2 *SailgramSharePlugin::infoObject()
{
    return new SailgramPluginInfo;
}

QString SailgramSharePlugin::pluginId() const
{
    return QStringLiteral("SailgramSharePlugin");
}