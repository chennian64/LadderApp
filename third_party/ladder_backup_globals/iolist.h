#ifndef IOLIST_H
#define IOLIST_H
#include "ldmicro.h"
#include "simulate.h"
constexpr int MAX_IO_SEEN_PREVIOUSLY = 512;
struct IoSeen {
    char    name[MAX_NAME_LEN];
    int     type;
    int     pin;
};
class IOList:public QObject
{
    Q_OBJECT
private:
    IoSeen _ioSeenPreviously[MAX_IO_SEEN_PREVIOUSLY];
    int _ioSeenPreviouslyCount{0};
    QDialog* _ioDialog{nullptr};
    QTreeWidget* _pinList{nullptr};
    QDialogButtonBox* _buttonBox{nullptr};
    QDialog* _analogSliderMain{nullptr};
    QSlider* _analogSliderTrackbar{nullptr};
    QLabel* _analogSliderLabel{nullptr};
    BOOL _analogSliderDone{false};
    BOOL _analogSliderCancel{false};
    PlcProgram* _plc{nullptr};
    Simulate* _simulate{nullptr};
    QTreeWidget* _ioList{nullptr};
public:
    IOList(PlcProgram* plc,Simulate* simulate,QTreeWidget* ioList);
    ~IOList()=default;
    int GenerateIoList(int prevSel);
    BOOL LoadIoListFromFile(FILE *f);
    void SaveIoListToFile(FILE *f);
    void ListView_RedrawItems(QTreeWidget* list, int min, int max);
    void ShowIoDialog(int item);
    void IoListProc(NMHDRQ *h);
private:
    void DestroyWindow();
    void AppendIo(char *name, int type);
    void AppendIoSeenPreviously(char *name, int type, int pin);
    void ExtractNamesFromCircuit(int which, void *any);
    void ValueProc(double value, char* name);
    void ValueProcHex(const QString& vs, char* name);
    void ValueProcBin(const QString& vs, char* name);
    void ShowValueSetPopup(char *name);
    void ShowValueSetPopupHex(char *name);
    void ShowValueSetPopupBin(char *name);
    void ShowAnalogSliderPopup(char *name);
    void ShowDisplayRenamePopup(char *name);
    void AnalogSliderProc(int Value, char* name);
    void MakeControls();
};

#endif // IOLIST_H
