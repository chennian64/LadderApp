using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class GenericCellTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private static ITreeTableViewRenderer s_generic = new GenericCellTreeTableViewRenderer();

	public static ITreeTableViewRenderer Generic => s_generic;

	public GenericCellTreeTableViewRenderer()
		: base(bPathEllipses: false)
	{
	}

	protected override string ConvertToString(object value)
	{
		if (value is GenericCellTreeTableViewCellData genericCellTreeTableViewCellData)
		{
			return genericCellTreeTableViewCellData.ToString();
		}
		return string.Empty;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		int num = base.GetPreferredWidth(node, nModelColumnIndex, g);
		if (node.CellValues[nModelColumnIndex] is GenericCellTreeTableViewCellData)
		{
			num += SystemInformation.VerticalScrollBarWidth;
		}
		return num;
	}
}
