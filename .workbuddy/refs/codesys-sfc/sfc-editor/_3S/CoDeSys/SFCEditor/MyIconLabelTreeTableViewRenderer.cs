using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.SFCEditor;

public class MyIconLabelTreeTableViewRenderer : LabelTreeTableViewRenderer
{
	private static ITreeTableViewRenderer s_normalString = new MyIconLabelTreeTableViewRenderer(bPathEllipses: false);

	private static ITreeTableViewRenderer s_pathString = new MyIconLabelTreeTableViewRenderer(bPathEllipses: true);

	public new static ITreeTableViewRenderer NormalString => s_normalString;

	public new static ITreeTableViewRenderer PathString => s_pathString;

	public MyIconLabelTreeTableViewRenderer(bool bPathEllipses)
		: base(bPathEllipses)
	{
	}

	public override void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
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
		MyIconLabelTreeTableViewCellData myIconLabelTreeTableViewCellData = node.CellValues[nColumnIndex] as MyIconLabelTreeTableViewCellData;
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		if (myIconLabelTreeTableViewCellData == null)
		{
			return;
		}
		if (myIconLabelTreeTableViewCellData.IsCategory)
		{
			using Brush brush = new SolidBrush(TreeTableView.GridLineColor);
			g.FillRectangle(brush, bounds.X, bounds.Y, bounds.Width, bounds.Height);
		}
		if (myIconLabelTreeTableViewCellData.Image != null)
		{
			g.DrawImageUnscaled(myIconLabelTreeTableViewCellData.Image, bounds.Left + 2, bounds.Top + (bounds.Height - SystemInformation.SmallIconSize.Height) / 2, SystemInformation.SmallIconSize.Width, SystemInformation.SmallIconSize.Height);
			bounds.X += SystemInformation.SmallIconSize.Width + 6;
			bounds.Width -= SystemInformation.SmallIconSize.Width + 6;
		}
		string text = ConvertToString(myIconLabelTreeTableViewCellData);
		if (text == null)
		{
			return;
		}
		StringFormat stringFormat = GetStringFormat(view, nColumnIndex);
		using (Brush brush2 = GetBackColorBrush(node, nColumnIndex))
		{
			g.FillRectangle(brush2, bounds);
		}
		using Brush brush3 = GetForeColorBrush(node, nColumnIndex);
		using Font font = new Font(view.Font, GetFontStyle(node, nColumnIndex));
		g.DrawString(text, font, brush3, bounds, stringFormat);
	}

	public override Rectangle GetEditableArea(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		Rectangle editableArea = base.GetEditableArea(node, nColumnIndex, g);
		if (node.CellValues[nColumnIndex] is MyIconLabelTreeTableViewCellData { Image: not null })
		{
			editableArea.X += SystemInformation.SmallIconSize.Width + 4;
			editableArea.Width -= SystemInformation.SmallIconSize.Width + 4;
		}
		return editableArea;
	}

	public override int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		MyIconLabelTreeTableViewCellData myIconLabelTreeTableViewCellData = node.CellValues[nColumnIndex] as MyIconLabelTreeTableViewCellData;
		int num = base.GetPreferredWidth(node, nColumnIndex, g);
		if (myIconLabelTreeTableViewCellData != null && myIconLabelTreeTableViewCellData.Image != null)
		{
			num += SystemInformation.SmallIconSize.Width + 4;
		}
		return num;
	}

	protected override string ConvertToString(object value)
	{
		if (!(value is MyIconLabelTreeTableViewCellData myIconLabelTreeTableViewCellData))
		{
			return string.Empty;
		}
		return base.ConvertToString(myIconLabelTreeTableViewCellData.Label);
	}

	protected override FontStyle GetFontStyle(TreeTableViewNode node, int nColumnIndex)
	{
		if (node.CellValues[nColumnIndex] is MyIconLabelTreeTableViewCellData { Image: not null })
		{
			return FontStyle.Bold;
		}
		return base.GetFontStyle(node, nColumnIndex);
	}
}
