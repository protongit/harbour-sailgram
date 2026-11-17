#ifndef SAILGRAMSHAREPLUGIN_H
#define SAILGRAMSHAREPLUGIN_H

#include <QObject>
#include <QtPlugin>

#include "sharingplugininterfacev2.h"
#include "sharingplugininfov2.h"
#include "sharingmethodinfo.h"
#include "sharingcontenthints.h"

class SailgramPluginInfo : public SharingPluginInfoV2
{
    Q_OBJECT
public:
    QList<SharingMethodInfo> info() const override;
    void query(const SharingContentHints &contentHints) override;
    void cancelQuery() override;
};

class SailgramSharePlugin : public QObject, public SharingPluginInterfaceV2
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.hensip.sailgram.sharing.plugin")
    Q_INTERFACES(SharingPluginInterfaceV2)
public:
    SharingPluginInfoV2 *infoObject() override;
    QString pluginId() const override;
};

#endif // SAILGRAMSHAREPLUGIN_H