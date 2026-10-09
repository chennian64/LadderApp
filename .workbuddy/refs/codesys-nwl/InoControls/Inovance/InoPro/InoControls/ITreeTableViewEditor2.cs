using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public interface ITreeTableViewEditor2 : ITreeTableViewEditor
{
	long GetPositionOffset(Control control);

	void SetPositionOffset(long lPositionOffset, Control control);
}
