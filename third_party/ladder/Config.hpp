#ifndef CONFIG_HPP
#define CONFIG_HPP
#include <QSettings>
#include <QVariant>
#include <memory>
class Configuration
{
public:
    Configuration(const QString& configName="mainWindow");
    ~Configuration();
    void Change(const QString& configName);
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
