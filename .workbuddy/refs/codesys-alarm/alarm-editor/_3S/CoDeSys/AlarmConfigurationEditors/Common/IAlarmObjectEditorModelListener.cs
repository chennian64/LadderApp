using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal interface IAlarmObjectEditorModelListener
{
	void SetEnabled(bool bEnabled);

	void FocusLost(Control control, AbstractTreeTableModel treeTableModel);

	void FocusGot(Control control, AbstractTreeTableModel treeTableModel, int iCaretPosition);

	void SetSelection(long nPosition, int nLength);
}
