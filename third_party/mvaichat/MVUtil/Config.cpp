#include "Config.hpp"
#include <QStandardPaths>
#include <QDir>

// 进程级活跃用户（仅 AI Agent 多用户版设置）。MVUtil 与 MVUtilAI 各自编译
// 本文件、各持一份静态副本；agent 进程只加载 MVUtilAI，MVisionFlow 进程只
// 加载 MVUtil，两边互不影响。
static QString s_activeUser;

QString Configuration::activeUser()
{
    return s_activeUser;
}

void Configuration::setActiveUser(const QString& user)
{
    s_activeUser = user;
}

QString Configuration::userDataRoot()
{
    if (s_activeUser.isEmpty())
        return QString();
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/users/") + s_activeUser;
}

Configuration::Configuration(const QString& configName, bool userScoped):_configName(configName)
{
    _setting=std::make_shared<QSettings>("MVision Software Inc.","MVision Inspector");
    QString group=configName;
    if(userScoped && !s_activeUser.isEmpty())
        group=QStringLiteral("users/%1/%2").arg(s_activeUser, configName);
    _setting->beginGroup(group);
}
Configuration::~Configuration()
{
    _setting->endGroup();
}
void Configuration::Change(const QString& configName)
{
    _configName=configName;
    _setting->endGroup();
    _setting->beginGroup(configName);
}
QVariant Configuration::get(const QString& name,const QVariant& defaultValue)const
{
    if(_setting==nullptr)
        return QVariant();
    return _setting->value(name,defaultValue);
}
void Configuration::set(const QString& name,const QVariant& value)
{
    if(_setting!=nullptr)
        _setting->setValue(name,value);
}
qint32 Configuration::getInt32(const QString& name,qint32 defaultValue)
{
    return get(name,defaultValue).toInt();
}
qint64 Configuration::getInt64(const QString& name,qint64 defaultValue)
{
    return get(name,defaultValue).toLongLong();
}
qreal Configuration::getDouble(const QString& name,qreal defaultValue)
{
    return get(name,defaultValue).toDouble();
}
QString Configuration::getString(const QString& name,const QString& defaultValue)
{
    return get(name,defaultValue).toString();
}
bool Configuration::getBoolean(const QString& name,bool defaultValue)
{
    return get(name,defaultValue).toBool();
}
QByteArray Configuration::getBin(const QString& name,const QByteArray& defaultValue)
{
    return get(name,defaultValue).toByteArray();
}
QStringList Configuration::getStringList(const QString& name,const QStringList& defaultValue)
{
    return get(name,defaultValue).toStringList();
}
QMap<QString,QVariant> Configuration::getMap(const QString& name,
                                              const QMap<QString,QVariant>& defaultValue)
{
    return get(name,defaultValue).toMap();
}
