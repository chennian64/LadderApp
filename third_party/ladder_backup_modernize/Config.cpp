#include "Config.hpp"
Configuration::Configuration(const QString& configName):_configName(configName)
{
    _setting=std::make_shared<QSettings>("MVision Software Inc.","MVision Inspector");
    _setting->beginGroup(configName);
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
