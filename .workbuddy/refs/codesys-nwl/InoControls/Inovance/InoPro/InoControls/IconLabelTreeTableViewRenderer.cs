using System;
using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public class IconLabelTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private static readonly int MAX_STRING_LENGTH = 4096;

	private static ITreeTableViewRenderer s_normalString = new IconLabelTreeTableViewRenderer(bPathEllipses: false);

	private static ITreeTableViewRenderer s_normalStringWithReadOnly = new IconLabelTreeTableViewRenderer(bPathEllipses: false, bConsiderReadOnly: true);

	private static ITreeTableViewRenderer s_pathString = new IconLabelTreeTableViewRenderer(bPathEllipses: true);

	private static ITreeTableViewRenderer s_pathStringWithReadOnly = new IconLabelTreeTableViewRenderer(bPathEllipses: true, bConsiderReadOnly: true);

	public new static ITreeTableViewRenderer NormalString => s_normalString;

	public new static ITreeTableViewRenderer NormalStringWithReadOnly => s_normalStringWithReadOnly;

	public new static ITreeTableViewRenderer PathString => s_pathString;

	public new static ITreeTableViewRenderer PathStringWithReadOnly => s_pathStringWithReadOnly;

	public IconLabelTreeTableViewRenderer(bool bPathEllipses)
		: base(bPathEllipses)
	{
	}

	public IconLabelTreeTableViewRenderer(bool bPathEllipses, bool bConsiderReadOnly)
		: base(bPathEllipses, bConsiderReadOnly)
	{
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is IconLabelTreeTableViewCellData iconLabelTreeTableViewCellData))
		{
			return string.Empty;
		}
		return base.ConvertToString(iconLabelTreeTableViewCellData.Label);
	}

	public override void DrawCell(TreeTableViewNode node, int nModelColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		if (g == null)
		{
			throw new ArgumentNullException("g");
		}
		TreeTableView view = node.View;
		if (view == null)
		{
			throw new ArgumentException("The node is not associated with a view.");
		}
		IconLabelTreeTableViewCellData iconLabelTreeTableViewCellData = node.CellValues[nModelColumnIndex] as IconLabelTreeTableViewCellData;
		Rectangle bounds = node.GetBounds(nModelColumnIndex, CellBoundsPortion.CellLabel);
		if (iconLabelTreeTableViewCellData == null)
		{
			return;
		}
		bool flag = false;
		if (_bConsiderReadOnly)
		{
			flag = node.View.ReadOnly;
			if (!flag && node.View != null)
			{
				ITreeTableNode modelNode = node.View.GetModelNode(node);
				if (modelNode != null)
				{
					flag |= !modelNode.IsEditable(nModelColumnIndex);
				}
			}
		}
		if (iconLabelTreeTableViewCellData.Image != null && bounds.Width > SystemInformation.SmallIconSize.Width + 4)
		{
			g.DrawImageUnscaled(iconLabelTreeTableViewCellData.Image, bounds.Left + 2, bounds.Top + (bounds.Height - SystemInformation.SmallIconSize.Height) / 2, SystemInformation.SmallIconSize.Width, SystemInformation.SmallIconSize.Height);
		}
		string text = ConvertToString(iconLabelTreeTableViewCellData);
		bounds.X += SystemInformation.SmallIconSize.Width + 6;
		bounds.Width -= SystemInformation.SmallIconSize.Width + 6;
		if (text == null || bounds.Width <= 0)
		{
			return;
		}
		text = text.Replace("\r\n", "  ").Replace("\r", "  ").Replace("\n", "  ");
		StringFormat stringFormat = GetStringFormat(view, nModelColumnIndex);
		using (Brush brush = GetBackColorBrush(node, nModelColumnIndex))
		{
			g.FillRectangle(brush, bounds);
		}
		using Brush brush2 = (flag ? GetReadOnlyForeColorBrush(node, nModelColumnIndex) : GetForeColorBrush(node, nModelColumnIndex));
		using Font font = new Font(view.Font, GetFontStyle(node, nModelColumnIndex));
		if (text.Length > MAX_STRING_LENGTH)
		{
			text = text.Substring(0, MAX_STRING_LENGTH);
		}
		if (brush2 is SolidBrush)
		{
			TextFormatFlags textFormatFlags = TextFormatFlags.EndEllipsis | TextFormatFlags.NoPrefix | TextFormatFlags.SingleLine | TextFormatFlags.VerticalCenter;
			if ((stringFormat.Trimming & StringTrimming.EllipsisPath) == StringTrimming.EllipsisPath)
			{
				textFormatFlags |= TextFormatFlags.PathEllipsis;
			}
			switch (stringFormat.Alignment)
			{
			case StringAlignment.Near:
				textFormatFlags |= TextFormatFlags.Default;
				break;
			case StringAlignment.Center:
				textFormatFlags |= TextFormatFlags.HorizontalCenter;
				break;
			case StringAlignment.Far:
				textFormatFlags |= TextFormatFlags.Right;
				break;
			}
			System.Windows.Forms.TextRenderer.DrawText(g, text, font, bounds, ((SolidBrush)brush2).Color, Color.Transparent, textFormatFlags);
		}
		else
		{
			g.DrawString(text, font, brush2, bounds, stringFormat);
		}
	}

	public override Rectangle GetEditableArea(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		Rectangle editableArea = base.GetEditableArea(node, nColumnIndex, g);
		editableArea.X += SystemInformation.SmallIconSize.Width + 4;
		editableArea.Width -= SystemInformation.SmallIconSize.Width + 4;
		return editableArea;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return base.GetPreferredWidth(node, nColumnIndex, g) + SystemInformation.SmallIconSize.Width + 4;
	}
}
