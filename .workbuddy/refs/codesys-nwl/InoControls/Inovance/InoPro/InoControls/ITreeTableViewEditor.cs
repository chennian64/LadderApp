using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public interface ITreeTableViewEditor
{
	object AcceptEdit(TreeTableViewNode node, Control control);

	Control BeginEdit(TreeTableViewNode node, int nColumnIndex, char cImmediate, ref bool bEditComplete);

	bool OneClickEdit(TreeTableViewNode node, int nColumnIndex);
}
