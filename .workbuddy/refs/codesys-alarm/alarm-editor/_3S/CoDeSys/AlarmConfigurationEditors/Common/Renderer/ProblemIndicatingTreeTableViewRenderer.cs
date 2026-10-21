using System.Drawing;
using System.Text;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common.Renderer;

internal abstract class ProblemIndicatingTreeTableViewRenderer : ColumnWidthPreservingTreeTableRenderer
{
	private static readonly Bitmap PROBLEM_BITMAP;

	private static readonly int PROBLEM_BITMAP_WIDTH;

	private int _iMinWidth;

	private bool _bDisabled;

	internal static Brush ProblemIndicatingBrush => new SolidBrush(Color.DarkGray);

	internal bool Disabled
	{
		set
		{
			_bDisabled = value;
		}
	}

	static ProblemIndicatingTreeTableViewRenderer()
	{
		PROBLEM_BITMAP = APEnvironment.Engine.ResourceManager.GetBitmap(typeof(ProblemIndicatingTreeTableViewRenderer), "_3S.CoDeSys.AlarmConfigurationEditors.Resources.Problem.png");
		PROBLEM_BITMAP_WIDTH = PROBLEM_BITMAP.Size.Width;
	}

	internal ProblemIndicatingTreeTableViewRenderer(int iMinWidth, bool bDisabled)
		: base(bPathEllipses: true)
	{
		_iMinWidth = iMinWidth;
		_bDisabled = bDisabled;
	}

	protected abstract bool ExistsProblem(TreeTableViewNode node, int nColumnIndex);

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (IsStoredColumnWidthAvailable(node, nColumnIndex))
		{
			return base.GetPreferredWidth(node, nColumnIndex, g);
		}
		int num = base.GetPreferredWidth(node, nColumnIndex, g);
		if (ExistsProblem(node, nColumnIndex))
		{
			num += PROBLEM_BITMAP.Size.Width + 4;
		}
		if (_iMinWidth < num)
		{
			return num;
		}
		return _iMinWidth;
	}

	protected override Brush GetForeColorBrush(TreeTableViewNode node, int nColumnIndex)
	{
		bool flag = _bDisabled;
		if (!flag)
		{
			flag = ExistsProblem(node, nColumnIndex);
		}
		if (flag)
		{
			return ProblemIndicatingBrush;
		}
		return base.GetForeColorBrush(node, nColumnIndex);
	}

	protected void DrawCellProblemIndicating(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node != null && g != null)
		{
			TreeTableView view = node.View;
			if (view != null && ExistsProblem(node, nColumnIndex))
			{
				DrawIconRightJustified(PROBLEM_BITMAP, node, nColumnIndex, g);
			}
		}
	}

	protected void DrawIconRightJustified(Bitmap bitmap, TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		g.DrawImage(bitmap, bounds.Left + bounds.Width - bitmap.Width - 2, bounds.Top + 1, bitmap.Size.Width, bitmap.Size.Height);
	}

	protected string GetTruncatedText(TreeTableView view, TreeTableViewNode node, int nColumnIndex, int iColWidth)
	{
		return GetTruncatedText(view, node, nColumnIndex, iColWidth, null);
	}

	protected string GetTruncatedText(TreeTableView view, TreeTableViewNode node, int nColumnIndex, int iColWidth, string stProblemText)
	{
		string stringRepresentation = GetStringRepresentation(node, nColumnIndex);
		return GetTruncatedText(view, node, nColumnIndex, iColWidth, stringRepresentation, stProblemText);
	}

	protected string GetTruncatedText(TreeTableView view, TreeTableViewNode node, int nColumnIndex, int iColWidth, string stText, string stProblemText)
	{
		using Font font = new Font(view.Font, base.GetFontStyle(node, nColumnIndex));
		if (ExistsProblem(node, nColumnIndex))
		{
			if (!string.IsNullOrEmpty(stProblemText))
			{
				stText = stProblemText;
			}
			iColWidth -= PROBLEM_BITMAP_WIDTH;
		}
		stText = GetTruncatedText(stText, iColWidth, font);
		return stText;
	}

	internal static string GetTruncatedText(string stText, int iColWidth, Font font)
	{
		int width = TextRenderer.MeasureText(stText, font).Width;
		if (width > iColWidth)
		{
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.Append(stText).Append("...");
			int num = stText.Length - 1;
			while (width > iColWidth && num >= 0)
			{
				stringBuilder.Remove(num, 1);
				stText = stringBuilder.ToString();
				width = TextRenderer.MeasureText(stText, font).Width;
				num--;
			}
		}
		return stText;
	}
}
