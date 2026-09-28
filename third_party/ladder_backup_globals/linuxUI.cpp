#include "linuxUI.h"


/// Brushes
const ColorReferanceQ BLACK_BR(0, 0, 0);
const ColorReferanceQ WHITE_BR(255, 255, 255);
const ColorReferanceQ GRAY_BR(128, 128, 128);
const ColorReferanceQ LTGRAY_BR(211, 211, 211);
const ColorReferanceQ DKGRAY_BR(169, 169, 169);

/// Variable to current text color
ColorReferanceQ HdcCurrentTextColor;

/// Variable to hold timers
std::vector<TimerRecordQ> timerRecords;

/// EnableMenuItem Variables
const UINT MF_ENABLEDQ = 0;
const UINT MF_GRAYEDQ = 1;
const UINT MF_CHECKEDQ = 2;
const UINT MF_UNCHECKEDQ = 3;

/// ListStore
QWidget* view;
 
/// Wraper function for gtk_window_has_toplevel_focus
BOOL GetFocusQ(QWidget* window)
{
    return TRUEQ;
}

ColorReferanceQ RGBQ(int red, int green, int blue)
{
    ColorReferanceQ col(red, green, blue);

    return col;
}


BOOL GetSaveFileNameQ(OPENFILENAMEQ *ofn)
{
    std::string strFilter;
    DWORD strFilterLen = 0;
    BOOL filterResetFlag = FALSEQ;
    char filename[15] = "Untitled";

    if (ofn->lpstrDefExt != nullptr)
        sprintf(filename, "Untitled.%s", ofn->lpstrDefExt);
    
    while(!((ofn->lpstrFilter[strFilterLen] == '\0') &&
        (ofn->lpstrFilter[strFilterLen + 1] == '\0')))
    {
        if(filterResetFlag)
        {
            strFilter = strFilter + "(";
            strFilter.append(&ofn->lpstrFilter[strFilterLen]);
            strFilter = strFilter + ");;";
            filterResetFlag = FALSEQ;
        }
        else
        {
            strFilter.append(&ofn->lpstrFilter[strFilterLen]);
            filterResetFlag = TRUEQ;
        }
        strFilterLen = strFilterLen + strlen(&ofn->lpstrFilter[strFilterLen]) +1;
    }
    
    QString file = QFileDialog::getSaveFileName(ofn->parentWindow, ofn->lpstrTitle,
        QStandardPaths::locate(QStandardPaths::HomeLocation,"",
            QStandardPaths::LocateDirectory)+ filename,
        strFilter.c_str());
    BOOL exitStatus;
    file.isEmpty() ? exitStatus = FALSEQ : exitStatus = TRUEQ;

    if (exitStatus)
    {
        strcpy(ofn->lpstrFile, file.toStdString().c_str());
    }

    return exitStatus;
}

BOOL GetOpenFileNameQ(OPENFILENAMEQ *ofn)
{
    std::string strFilter;
    DWORD strFilterLen = 0;
    BOOL filterResetFlag = FALSEQ;
    while(!((ofn->lpstrFilter[strFilterLen] == '\0') &&
        (ofn->lpstrFilter[strFilterLen + 1] == '\0')))
    {
        if(filterResetFlag)
        {
            strFilter = strFilter + "(";
            strFilter.append(&ofn->lpstrFilter[strFilterLen]);
            strFilter = strFilter + ");;";
            filterResetFlag = FALSEQ;
        }
        else
        {
            strFilter.append(&ofn->lpstrFilter[strFilterLen]);
            filterResetFlag = TRUEQ;
        }
        strFilterLen = strFilterLen + strlen(&ofn->lpstrFilter[strFilterLen]) +1;
    }
    // printf("patterns:%s\n",strFilter.c_str() );
    QString filename = QFileDialog::getOpenFileName(ofn->parentWindow, ofn->lpstrTitle,
        QStandardPaths::locate(QStandardPaths::HomeLocation,".",
            QStandardPaths::LocateDirectory),
        strFilter.c_str());
    if(filename.isEmpty())
    {
        return FALSEQ;
    }
    
        strcpy(ofn->lpstrFile,filename.toStdString().c_str());
        // printf("FileName:%s",ofn->lpstrFile);

    return TRUEQ;
}


void EnableMenuItemQ(MenuPtr MenuName, QAction* MenuItem, UINT CheckEnabledItem)
{
    switch (CheckEnabledItem){
        case MF_ENABLEDQ :
           MenuItem->setEnabled(true);
        break;
        case MF_GRAYEDQ :
           MenuItem->setEnabled(false);
        break; 
    }
}

// Special function designed for qt, since disabling top-level menu
// Does not disable its child menus. They can still be accessed via
// keyboard shortcuts
void EnableMenuItemQ(MenuPtr MenuName, MenuPtr MenuItem, UINT CheckEnabledItem)
{
    QList<QAction *> MenuList = MenuItem->actions();
    QList<QAction *>::iterator item = MenuList.begin();
    switch (CheckEnabledItem){
        case MF_ENABLEDQ :
            while((item != MenuList.end()))/* || !(MenuList->isEmpty))*/
            {
                (*item)->setEnabled(true);
                (*item)->blockSignals(false);
                item++;
            }
           MenuItem->setEnabled(true);
           MenuItem->blockSignals(false);
        break;
        case MF_GRAYEDQ :
            while((item != MenuList.end()))/* || !(MenuList->isEmpty))*/
            {
                (*item)->setEnabled(false);
                (*item)->blockSignals(true);
                item++;
            }
           MenuItem->setEnabled(false);
           MenuItem->blockSignals(true);
        break; 
    }
}

void CheckMenuItemQ(MenuPtr MenuName, QAction* MenuItem, UINT Check)
{
    switch (Check){
        case MF_CHECKEDQ :
            MenuItem->setChecked(true);
        break;
        case MF_UNCHECKEDQ :
            MenuItem->setChecked(false);
        break;
    }
}

HANDLE GetStockObjectQ(int fnObject)
{
    switch(fnObject)
    {
        case BLACK_BRUSHQ:
            return (HANDLE)&BLACK_BR;
            break;
        case WHITE_BRUSHQ:
            return (HANDLE)&WHITE_BR;
            break;
        case GRAY_BRUSHQ:
            return (HANDLE)&GRAY_BR;
            break;
        case LTGRAY_BRUSHQ:
            return (HANDLE)&LTGRAY_BR;
            break;
        case DKGRAY_BRUSHQ:
            return (HANDLE)&DKGRAY_BR;
            break;
        default:
            return (HANDLE)&WHITE_BR;
    }
}

void SelectObjectQ(PainterPtr hcr, FontPtr hfont)
{
    if (hcr == nullptr)
        return;
    QFont qtfont = hcr->font();
    qtfont.setFamily(hfont->lpszFace);
    qtfont.setPixelSize(hfont->nHeight - 3);
    qtfont.setFixedPitch(TRUEQ);
    qtfont.setStyle(hfont->fdwItalic ? QFont::StyleItalic : QFont::StyleNormal);
    qtfont.setWeight(hfont->fnWeight == FW_BOLDQ ? QFont::Bold : QFont::Normal);
    hcr->setFont(qtfont);
}

ColorPtr CreateBrushIndirectQ(BrushLogPtr plb)
{
    ColorReferanceQ* brush = new ColorReferanceQ;
    brush->setRgb(  plb->lbColor.red(), 
                    plb->lbColor.green(),
                    plb->lbColor.blue(),
                    (plb->lbStyle == BS_SOLIDQ) ? 255 : 51);

    return brush;
}

FontPtr CreateFontQ(int nHeight, int nWidth, int nOrientation, int fnWeight,
    DWORD fdwItalic, const char* lpszFace)
{
    FontPtr font = (FontPtr)malloc(strlen(lpszFace) + 1 + sizeof(FontReferance));
    font->nHeight = nHeight;
    font->nWidth = nWidth;
    font->nOrientation = nOrientation;
    font->fnWeight = fnWeight;
    font->fdwItalic = fdwItalic;
    font->lpszFace = static_cast<char *>(malloc(strlen(lpszFace)+1));
    strcpy(font->lpszFace, lpszFace);
    return font;
}

void SetBkColorQ(QWidget* widget, PainterPtr hcr, ColorReferanceQ bkCol)
{
    QPalette pal = widget->palette();
    pal.setColor(QPalette::Window, bkCol);
    widget->setPalette(pal);
}

void SetTextColorQ(PainterPtr hcr, ColorReferanceQ color)
{
    if (hcr == nullptr)
        return;
    QPen qtpen = hcr->pen();
    qtpen.setColor(color);
    hcr->setPen(qtpen);
    HdcCurrentTextColor = color;
    // gdk_cairo_set_source_rgba (hcr, &color);
}

void TextOutQ(QWidget* hWid, PainterPtr hcr, int nXStart, int nYStart, const char* lpString, int cchString)
{
    if (hcr == nullptr)
        return;
    int width = hWid->width();
    int height = hWid->height();
    BOOL resize_flag = FALSEQ;
    QFont newFont= hcr->font();
    char* text = static_cast<char *>(malloc(cchString));
    strncpy(text, lpString, cchString);
    text[cchString] = '\0';

    hcr->drawText(nXStart, nYStart, QString::fromUtf8(text));
}

ColorReferanceQ GetTextColorQ(PainterPtr Hdc)
{
    return HdcCurrentTextColor;
}


int FillRectQ(PainterPtr hDC, const QRect *lprc, ColorPtr hbr)
{
    if (hDC == nullptr)
        return -1;
    QBrush curbrush = hDC->brush();
    curbrush.setColor(*hbr);
    curbrush.setStyle(Qt::SolidPattern);
    hDC->setBrush(curbrush);
    hDC->drawRect(*lprc);    
    return 0;
}


