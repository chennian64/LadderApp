using System;
using System.Drawing;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.UtilitiesContrib;

namespace _3S.CoDeSys.SFCEditor;

public class MyCheckBoxTreeTableViewRenderer : ITreeTableViewRenderer
{
	private static Image s_checkedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "_3S.CoDeSys.Controls.Controls.Checked.bmp", Point.Empty);

	private static Image s_uncheckedImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "_3S.CoDeSys.Controls.Controls.Unchecked.bmp", Point.Empty);

	private static Image s_checkedDisabledImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "_3S.CoDeSys.Controls.Controls.CheckedDisabled.bmp", Point.Empty);

	private static Image s_uncheckedDisabledImage = ResourceHelper.LoadBitmap(typeof(TreeTableView), "_3S.CoDeSys.Controls.Controls.UncheckedDisabled.bmp", Point.Empty);

	private static ITreeTableViewRenderer s_checkBox = new MyCheckBoxTreeTableViewRenderer();

	public static ITreeTableViewRenderer CheckBox => s_checkBox;

	public virtual void DrawCell(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		MyCheckBoxTreeTableViewCellData myCheckBoxTreeTableViewCellData = node.CellValues[nColumnIndex] as MyCheckBoxTreeTableViewCellData;
		Rectangle bounds = node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
		if (myCheckBoxTreeTableViewCellData == null)
		{
			return;
		}
		if (myCheckBoxTreeTableViewCellData.IsCategory)
		{
			using Brush brush = new SolidBrush(TreeTableView.GridLineColor);
			g.FillRectangle(brush, bounds.X, bounds.Y, bounds.Width, bounds.Height);
		}
		if (!myCheckBoxTreeTableViewCellData.Hidden)
		{
			Image image = ((nColumnIndex != 2) ? (myCheckBoxTreeTableViewCellData.Checked ? s_checkedImage : s_uncheckedImage) : ((!(node.CellValues[1] as MyCheckBoxTreeTableViewCellData).Checked) ? (myCheckBoxTreeTableViewCellData.Checked ? s_checkedDisabledImage : s_uncheckedDisabledImage) : (myCheckBoxTreeTableViewCellData.Checked ? s_checkedImage : s_uncheckedImage)));
			g.DrawImageUnscaled(image, bounds.Left + (bounds.Width - image.Width) / 2, bounds.Top + (bounds.Height - image.Height) / 2, image.Width, image.Height);
		}
	}

	public virtual Rectangle GetEditableArea(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		return node.GetBounds(nColumnIndex, CellBoundsPortion.CellLabel);
	}

	public virtual int GetPreferredWidth(TreeTableViewNode node, int nColumnIndex, Graphics g)
	{
		return s_checkedImage.Width;
	}

	public virtual string GetStringRepresentation(TreeTableViewNode node, int nColumnIndex)
	{
		return string.Empty;
	}
}
