#include "linuxUI.h"


/// Brushes
const ColorReferanceQ UiPort::BLACK_BR(0, 0, 0);
const ColorReferanceQ UiPort::WHITE_BR(255, 255, 255);
const ColorReferanceQ UiPort::GRAY_BR(128, 128, 128);
const ColorReferanceQ UiPort::LTGRAY_BR(211, 211, 211);
const ColorReferanceQ UiPort::DKGRAY_BR(169, 169, 169);

/// Variable to current text color
ColorReferanceQ UiPort::HdcCurrentTextColor;


/// EnableMenuItem Variables
const UINT UiPort::MF_ENABLEDQ = 0;
const UINT UiPort::MF_GRAYEDQ = 1;
const UINT UiPort::MF_CHECKEDQ = 2;
const UINT UiPort::MF_UNCHECKEDQ = 3;

 
/// Wraper function for gtk_window_has_toplevel_focus
BOOL UiPort::GetFocusQ(QWidget* window)
{
    return TRUEQ;
}

ColorReferanceQ UiPort::RGBQ(int red, int green, int blue)
{
    ColorReferanceQ col(red, green, blue);

    return col;
}


BOOL UiPort::GetSaveFileNameQ(OPENFILENAMEQ *ofn)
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

BOOL UiPort::GetOpenFileNameQ(OPENFILENAMEQ *ofn)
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


void UiPort::EnableMenuItemQ(MenuPtr MenuName, QAction* MenuItem, UINT CheckEnabledItem)
{
    switch (CheckEnabledItem){
        case UiPort::MF_ENABLEDQ :
           MenuItem->setEnabled(true);
        break;
        case UiPort::MF_GRAYEDQ :
           MenuItem->setEnabled(false);
        break; 
    }
}

// Special function designed for qt, since disabling top-level menu
// Does not disable its child menus. They can still be accessed via
// keyboard shortcuts
void UiPort::EnableMenuItemQ(MenuPtr MenuName, MenuPtr MenuItem, UINT CheckEnabledItem)
{
    QList<QAction *> MenuList = MenuItem->actions();
    QList<QAction *>::iterator item = MenuList.begin();
    switch (CheckEnabledItem){
        case UiPort::MF_ENABLEDQ :
            while((item != MenuList.end()))/* || !(MenuList->isEmpty))*/
            {
                (*item)->setEnabled(true);
                (*item)->blockSignals(false);
                item++;
            }
           MenuItem->setEnabled(true);
           MenuItem->blockSignals(false);
        break;
        case UiPort::MF_GRAYEDQ :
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

void UiPort::CheckMenuItemQ(MenuPtr MenuName, QAction* MenuItem, UINT Check)
{
    switch (Check){
        case UiPort::MF_CHECKEDQ :
            MenuItem->setChecked(true);
        break;
        case UiPort::MF_UNCHECKEDQ :
            MenuItem->setChecked(false);
        break;
    }
}

HANDLE UiPort::GetStockObjectQ(int fnObject)
{
    switch(fnObject)
    {
        case BLACK_BRUSHQ:
            return (HANDLE)&UiPort::BLACK_BR;
            break;
        case WHITE_BRUSHQ:
            return (HANDLE)&UiPort::WHITE_BR;
            break;
        case GRAY_BRUSHQ:
            return (HANDLE)&UiPort::GRAY_BR;
            break;
        case LTGRAY_BRUSHQ:
            return (HANDLE)&UiPort::LTGRAY_BR;
            break;
        case DKGRAY_BRUSHQ:
            return (HANDLE)&UiPort::DKGRAY_BR;
            break;
        default:
            return (HANDLE)&UiPort::WHITE_BR;
    }
}

void UiPort::SelectObjectQ(PainterPtr hcr, FontPtr hfont)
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

ColorPtr UiPort::CreateBrushIndirectQ(BrushLogPtr plb)
{
    ColorReferanceQ* brush = new ColorReferanceQ;
    brush->setRgb(  plb->lbColor.red(), 
                    plb->lbColor.green(),
                    plb->lbColor.blue(),
                    (plb->lbStyle == BS_SOLIDQ) ? 255 : 51);

    return brush;
}

FontPtr UiPort::CreateFontQ(int nHeight, int nWidth, int nOrientation, int fnWeight,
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

void UiPort::SetBkColorQ(QWidget* widget, PainterPtr hcr, ColorReferanceQ bkCol)
{
    QPalette pal = widget->palette();
    pal.setColor(QPalette::Window, bkCol);
    widget->setPalette(pal);
}

void UiPort::SetTextColorQ(PainterPtr hcr, ColorReferanceQ color)
{
    if (hcr == nullptr)
        return;
    QPen qtpen = hcr->pen();
    qtpen.setColor(color);
    hcr->setPen(qtpen);
    UiPort::HdcCurrentTextColor = color;
    // gdk_cairo_set_source_rgba (hcr, &color);
}

void UiPort::TextOutQ(QWidget* hWid, PainterPtr hcr, int nXStart, int nYStart, const char* lpString, int cchString)
{
    (void)hWid;
    if (hcr == nullptr || lpString == nullptr || cchString <= 0)
        return;
    // Draw the cchString bytes straight from the caller's buffer. The old body
    // round-tripped through the heap:
    //     char* text = malloc(cchString);
    //     strncpy(text, lpString, cchString);
    //     text[cchString] = '\0';        // writes one byte PAST the block
    // Every per-character call site passes cchString == 1, so that NUL write
    // landed one byte past a 1-byte block -- corrupting the debug heap on every
    // single glyph drawn -- and the buffer was never freed either, leaking one
    // block per character. QByteArray(lpString, cchString) only views the bytes,
    // so there is no allocation, no overflow and no leak.
    hcr->drawText(nXStart, nYStart, QString::fromUtf8(QByteArray(lpString, cchString)));
}

ColorReferanceQ UiPort::GetTextColorQ(PainterPtr Hdc)
{
    return UiPort::HdcCurrentTextColor;
}


int UiPort::FillRectQ(PainterPtr hDC, const QRect *lprc, ColorPtr hbr)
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


