using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class MultilineTextTreeTableViewRenderer : LabelTreeTableViewRenderer, ITreeTableViewRenderer2, ITreeTableViewRenderer
{
	private const string LINEFEED = "\r\n";

	private static readonly Bitmap LINEFEED_BITMAP = ResourceHelper.LoadBitmap(typeof(TreeTableView), "Inovance.InoPro.InoControls.Images.Linefeed.png", Point.Empty);

	private static readonly int LINEFEED_BITMAP_WIDTH = LINEFEED_BITMAP.Size.Width;

	private static ITreeTableViewRenderer s_multilineString = new MultilineTextTreeTableViewRenderer();

	public static ITreeTableViewRenderer MultilineString => s_multilineString;

	public MultilineTextTreeTableViewRenderer()
		: base(bPathEllipses: true)
	{
	}

	public override void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null || g == null)
		{
			return;
		}
		TreeTableView view = node.View;
		if (view == null || !(node.CellValues[nModelColumnIndex] is string))
		{
			return;
		}
		StringFormat stringFormat = GetStringFormat(view, nModelColumnIndex);
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		using Brush brush = base.GetForeColorBrush(node, nModelColumnIndex);
		string truncatedText = GetTruncatedText(view, node, nModelColumnIndex, bounds.Width);
		int num = -1;
		if (!string.IsNullOrEmpty(truncatedText))
		{
			num = truncatedText.IndexOf("\r\n");
		}
		if (0 > num)
		{
			g.DrawString(truncatedText, view.Font, brush, bounds, stringFormat);
			return;
		}
		truncatedText = truncatedText.Substring(0, num);
		int iColWidth = bounds.Width - LINEFEED_BITMAP_WIDTH;
		truncatedText = GetTruncatedText(view, node, nModelColumnIndex, iColWidth, truncatedText);
		g.DrawString(truncatedText, view.Font, brush, bounds, stringFormat);
		DrawIconRightJustified(LINEFEED_BITMAP, node, nModelColumnIndex, g);
	}

	private void DrawIconRightJustified(Bitmap bitmap, TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		g.DrawImage(bitmap, bounds.Left + bounds.Width - bitmap.Width - 2, bounds.Top + 1, bitmap.Size.Width, bitmap.Size.Height);
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		string stringRepresentation = GetStringRepresentation(node, nColumnIndex);
		if (stringRepresentation != null && stringRepresentation.Contains("\r\n"))
		{
			return base.GetPreferredWidth(node, nColumnIndex, g) + LINEFEED_BITMAP_WIDTH + 4;
		}
		return base.GetPreferredWidth(node, nColumnIndex, g);
	}

	protected override string GetStringForPreferredWidth(TreeTableViewNode node, int nColumnIndex)
	{
		string stringRepresentation = GetStringRepresentation(node, nColumnIndex);
		if (stringRepresentation != null)
		{
			int num = stringRepresentation.IndexOf("\r\n");
			if (num >= 0)
			{
				return stringRepresentation.Substring(0, num);
			}
		}
		return base.GetStringRepresentation(node, nColumnIndex);
	}

	public override string GetStringRepresentation(TreeTableViewNode node, int nModelColumnIndex)
	{
		object obj = node.CellValues[nModelColumnIndex];
		if (obj == null)
		{
			return base.GetStringRepresentation(node, nModelColumnIndex);
		}
		return ConvertToString(obj);
	}

	private static string GetTruncatedText(string stText, int iColWidth, Font font)
	{
		int width = System.Windows.Forms.TextRenderer.MeasureText(stText, font).Width;
		if (width > iColWidth)
		{
			LStringBuilder lStringBuilder = new LStringBuilder();
			string text = stText;
			lStringBuilder.Append(stText).Append("...");
			int num = stText.Length - 1;
			while (width > iColWidth && num >= 0)
			{
				if (num - 19 > 0)
				{
					lStringBuilder.Remove(num - 19, 20);
				}
				else
				{
					lStringBuilder.Remove(num, 1);
				}
				stText = lStringBuilder.ToString();
				width = System.Windows.Forms.TextRenderer.MeasureText(stText, font).Width;
				num = ((num - 19 <= 0) ? (num - 1) : (num - 20));
			}
			num++;
			for (int i = 0; i < 20; i++)
			{
				if (num >= text.Length)
				{
					stText = lStringBuilder.ToString();
					return stText;
				}
				lStringBuilder.Insert(num, text[num]);
				stText = lStringBuilder.ToString();
				width = System.Windows.Forms.TextRenderer.MeasureText(stText, font).Width;
				num++;
				if (width > iColWidth)
				{
					lStringBuilder.Remove(num - 1, 1);
					stText = lStringBuilder.ToString();
					return stText;
				}
			}
		}
		return stText;
	}

	private string GetTruncatedText(TreeTableView view, TreeTableViewNode node, int nColumnIndex, int iColWidth)
	{
		string stringRepresentation = GetStringRepresentation(node, nColumnIndex);
		return GetTruncatedText(view, node, nColumnIndex, iColWidth, stringRepresentation);
	}

	private string GetTruncatedText(TreeTableView view, TreeTableViewNode node, int nColumnIndex, int iColWidth, string stText)
	{
		using Font font = new Font(view.Font, base.GetFontStyle(node, nColumnIndex));
		stText = GetTruncatedText(stText, iColWidth, font);
		return stText;
	}

	public bool NeedsTooltip(TreeTableViewNode node, int nColumnIndex)
	{
		return GetStringRepresentation(node, nColumnIndex).Contains("\r\n");
	}
}
