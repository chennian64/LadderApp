#include "ldcell.h"
#include "export.h"
#include <QtCore/QByteArray>

// ---- 诊断计数（进程级）：--shot 探针 ld_layout_active 经 export 层读取 ----
unsigned LdDiagLayoutsBuilt = 0;
unsigned LdDiagCellsEmitted = 0;
unsigned LdDiagAdvanceMismatch = 0;
unsigned LdDiagPowMismatch = 0;
unsigned LdDiagBoundsMismatch = 0;
unsigned LdDiagEnInactive = 0;

static int LdReadEnvInt(const char *name, int defVal, int lo, int hi)
{
    const QByteArray v = qgetenv(name);
    if(v.isEmpty()) return defVal;
    bool ok = false;
    const int n = v.toInt(&ok);
    if(!ok) return defVal;
    if(n < lo) return lo;
    if(n > hi) return hi;
    return n;
}

int LdEnvLayoutLevel()
{
    static int s_level = -1;   // 进程内解析一次：绘制热路径不再碰环境
    if(s_level < 0) s_level = LdReadEnvInt("LD_LAYOUT", 4, 0, 4);
    return s_level;
}

int LdEnvBoundsDiag()
{
    static int s_on = -1;
    if(s_on < 0) s_on = LdReadEnvInt("LD_BOUNDS", 0, 0, 1);
    return s_on;
}

int LdEnvParallelBrace()
{
    static int s_on = -1;
    if(s_on < 0) s_on = LdReadEnvInt("LD_BRACE", 0, 0, 1);
    return s_on;
}

int LdEnvContactChar()
{
    static int s_on = -1;
    if(s_on < 0) s_on = LdReadEnvInt("LD_CONTACT_CHAR", 1, 0, 1);
    return s_on;
}

// ---- --shot 探针：布局引擎诊断快照（字段序见 export.h 的声明处）----
extern "C" int LdLayoutGetStats(int* out, int cap)
{
    if(out == nullptr || cap < 7) return -1;
    out[0] = LdEnvLayoutLevel();
    out[1] = (int)LdDiagLayoutsBuilt;
    out[2] = (int)LdDiagCellsEmitted;
    out[3] = (int)LdDiagAdvanceMismatch;
    out[4] = (int)LdDiagPowMismatch;
    out[5] = (int)LdDiagBoundsMismatch;
    out[6] = (int)LdDiagEnInactive;
    return 7;
}
