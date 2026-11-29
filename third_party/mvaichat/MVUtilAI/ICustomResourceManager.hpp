#pragma once
#include <QPixmap>
#include <QIcon>
#include <QColor>
#include <QString>
#include "MVUtilAIGlobal.hpp"
#include <QListWidget>

// Forward declarations (no dependency on QtNodes/MVision headers)
class ErrorLogView;
namespace QtNodes {
class FlowScene;
class FlowView;
class NodeDataModel;
class NodeOutput;
enum class NodeValidationState;
}

enum ChangeValueFlag
{
    SelfValueChange,
    CurrentStartValueChange,
    AllValueChange,
    FunctionBlockValueChange
};
enum AutoLearningState
{
    NormalLearning,
    OKLearning,
    NGLearning,
    Relearning
};
enum ThreeDDisplayMode
{
    PointMode,
    LineMode,
    SurfaceMode
};

class MVUTILAI_EXPORT ICustomResourceManager:public QObject
{
    Q_OBJECT
public:
    virtual ~ICustomResourceManager() = default;

    virtual QPixmap getCustomIcon(qint32 w = -1, qint32 h = -1) = 0;
    virtual QPixmap getCustomLogoIcon(qint32 w = -1, qint32 h = -1) = 0;
    virtual QString getCustomIconPath() const = 0;
    virtual QString getCustomText() = 0;
    virtual QString getCustomAppName() = 0;
    virtual QString getCustomAppVersion() = 0;
    virtual QString curPdtName() const = 0;
    virtual QString curSimPath() const { return {}; }
    virtual QString getCurrentFlowFileName() const = 0;
    virtual bool isDarkTheme() const = 0;
    virtual QString getUserName() const = 0;
    virtual QColor getHeadColor(const QString& modelName)const=0;
    virtual bool isUserLogger()const = 0;
    virtual bool isErrorLogger()const = 0;
    virtual QtNodes::FlowScene* addSceneView(const QString& fid,const QString& name)const = 0;
    virtual void changeSceneView(const QString& fid)const = 0;
    virtual QtNodes::FlowView* getCurrentFlowView()const = 0;
    virtual ChangeValueFlag getChangeValueFlag()const = 0;
    virtual QString getCurrentFunctionBlockID()const = 0;
    virtual bool isAllStoped()const = 0;
    virtual void updateTableChanged(const QMap<QString,QString>& ref)const = 0;
    virtual QByteArray getIconContents(const QString& name)const=0;
    virtual void updateErrorInfo(const QString& error,QtNodes::NodeValidationState state)const = 0;
    virtual bool isCurrentModel(QtNodes::NodeDataModel* model)const = 0;
    virtual bool isShieldError()const = 0;
    virtual void updateToolSnapshot(bool init=true)const = 0;
    virtual bool isFormulaParam(const QString& uid)const = 0;
    virtual QWidget* getImageWidget()const = 0;
    virtual void takeBackImageWidget()const = 0;
    virtual QtNodes::FlowScene* getFlowScene()const = 0;
    virtual QtNodes::FlowView* getFlowView()const = 0;
    virtual QPixmap getIcon(const QString& name)const = 0;
    virtual void showGlobalScriptHelp()const = 0;
    virtual void updateErrorInfoFlag(const QString& error,qint32 flag)const = 0;
    virtual void enableRunState(bool state)const = 0;
    virtual void enableClearState(bool state)const = 0;
    virtual void appendInformation(const QString& text,const QString& format,bool clear) = 0;
    virtual QList<std::shared_ptr<QtNodes::NodeOutput>> getOutputs(qint32& maxCount)const = 0;
    virtual QList<std::shared_ptr<QtNodes::NodeOutput>> getOutputsByName(const QString& name,qint32& maxCount)const = 0;
    virtual QMap<QString,QAction*> getAllActions()const = 0;
    virtual QAction* getActionByName(const QString& name)const = 0;
    virtual void changeFlowByKey(const QString& key)const = 0;
    virtual void changeFlow(const QString& name)const = 0;
    virtual bool isFlowStateChanging()const = 0;
    virtual void resetFlow()const = 0;
    virtual QString getFormulaName()const = 0;
    virtual bool switchFormulaRun(const QString& name)const = 0;
    virtual void updateFormulaValue() const = 0;
    virtual bool isFullScreenAll() const = 0;
    virtual bool isMainWindowVisible() const = 0;
    virtual bool isShowRunMenu() const = 0;
    virtual void exitRunFullScreen()const  = 0;
    virtual QString getMainWindowTitle()const = 0;
    virtual void clearAllResult()const = 0;
    virtual bool isShowRunClearButton()const = 0;
    virtual bool isEnableGlobalButton()const = 0;
    virtual QAction* getActionByObjectName(const QString& name)const = 0;
    virtual QStringList getGlobalButtonNames()const = 0;
    virtual QStringList getGlobalButtonIcons()const = 0;
    virtual void setGlobalButtonNames(const QStringList& gn)const = 0;
    virtual void setGlobalButtonIcons(const QStringList& gn)const = 0;
    virtual void globalButtonAction(qint32 id) = 0;
    virtual AutoLearningState getLearningState()const = 0;
    virtual void doubleClickErrorInfo(ErrorLogView* errorLog)const = 0;
    virtual void errorShowImpl(ErrorLogView* errorLog,qint32 maxCount,const QString& error,qint32 flag)const = 0;
    virtual bool isClosing()const = 0;
    virtual void updateFuncs()const = 0;
    virtual QDialog* getFormulaDialog()const = 0;
    virtual void grabState()const = 0;
    virtual void endGrabState()const = 0;
    virtual void debugState()const = 0;
    virtual void genCachedImageLayout(QtNodes::NodeDataModel* model,bool cast=false)const = 0;
    virtual ThreeDDisplayMode get3dDisplayMode()const = 0;
    virtual void set3dDisplayMode(ThreeDDisplayMode mode)const = 0;
    virtual qint32 get3dSample()const = 0;
    virtual void set3dSample(qint32 sample)const = 0;
    virtual qint32 getPointSize3d()const = 0;
    virtual void setPointSize3d(qint32 pointSize)const = 0;
    virtual qreal getMaxDistance3d()const = 0;
    virtual void setMaxDistance3d(qreal maxDistance)const = 0;
    virtual void setRainbow3d(bool rainbow)const = 0;
    virtual bool isRainbow3d()const = 0;
    virtual QDialog* getFakeVarDialog(QtNodes::NodeDataModel* model,const QString& name)const = 0;
    virtual QDialog* getGrabberdialog(QWidget* parent)const = 0;
    virtual void setGrabberSelf(QDialog* w)const = 0;
    virtual void releaseGrabber()const = 0;
    virtual QMap<QString,QAction*> getToolActions()const = 0;
Q_SIGNALS:
    void updateError(const QString& error,qint32 flag);
    void appendInformationSignal(const QString& str,const QString& format,bool clear);
    void globalButtonActionSignal(qint32 id);
    void reloadClientEvent();
    void simPathChanged();
public:
    static ICustomResourceManager* instance() noexcept { return _instance; }
    static void setInstance(ICustomResourceManager* inst) { _instance = inst; }

private:
    static ICustomResourceManager* _instance;
};
