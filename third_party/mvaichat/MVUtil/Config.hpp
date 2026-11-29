#ifndef CONFIG_HPP
#define CONFIG_HPP
#include <QSettings>
#include <QVariant>
#include <QString>
#include <memory>
#include "MVUtilGlobal.hpp"
class MVUTIL_EXPORT Configuration
{
public:
    /// userScoped=true 时组名前缀当前活跃用户（users/<name>/<configName>），
    /// 供 AI Agent 多用户版按人隔离配置；默认 false 保持既有行为逐字节不变。
    Configuration(const QString& configName="mainWindow", bool userScoped=false);
    ~Configuration();
    void Change(const QString& configName);
    /// 进程级活跃用户名：仅 AI Agent 多用户版在启动时设置一次。
    /// 空 = 不加前缀（MVisionFlow 等既有产品不受影响）。
    static void setActiveUser(const QString& user);
    static QString activeUser();
    /// 按用户的数据根：%APPDATA%/.../users/<name>/（未登录返回空串）
    static QString userDataRoot();
    QVariant get(const QString& name,const QVariant& defaultValue=QVariant())const;
    qint32 getInt32(const QString& name,qint32 defaultValue=0);
    qint64 getInt64(const QString& name,qint64 defaultValue=0);
    qreal getDouble(const QString& name,qreal defaultValue=0.0);
    QString getString(const QString& name,const QString& defaultValue="");
    bool getBoolean(const QString& name,bool defaultValue=false);
    QByteArray getBin(const QString& name,const QByteArray& defaultValue=QByteArray());
    QStringList getStringList(const QString& name,const QStringList& defaultValue=QStringList());
    QMap<QString,QVariant> getMap(const QString& name,const QMap<QString,QVariant>& defaultValue=QMap<QString,QVariant>());
    void set(const QString& name,const QVariant& value);
private:
    QString _configName;
    std::shared_ptr<QSettings> _setting{nullptr};
};

#endif // SVGLOADER_HPP
