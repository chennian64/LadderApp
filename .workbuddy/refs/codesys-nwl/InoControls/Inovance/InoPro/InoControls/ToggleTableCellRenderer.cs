using System;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.UtilitiesContrib;

namespace Inovance.InoPro.InoControls;

public class ToggleTableCellRenderer : BaseTableCellRenderer
{
	private HorizontalAlignment _alignment;

	private Bitmap _checkedBitmap;

	private Bitmap _uncheckedBitmap;

	public ToggleTableCellRenderer(HorizontalAlignment alignment)
	{
		_alignment = alignment;
		_checkedBitmap = ResourceHelper.LoadBitmap(GetType(), "Inovance.InoPro.InoControls.Images.Checked.bmp", Point.Empty);
		_uncheckedBitmap = ResourceHelper.LoadBitmap(GetType(), "Inovance.InoPro.InoControls.Images.Unchecked.bmp", Point.Empty);
	}

	public override void Draw(Graphics g, TableView tableView, int nRow, int nColumn)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		Rectangle cellBounds = tableView.GetCellBounds(nRow, nColumn);
		if (tableCell == null)
		{
			return;
		}
		object value = tableCell.Value;
		Brush backBrush = GetBackBrush(tableView, nRow, nColumn);
		Pen focusPen = GetFocusPen(tableView, nRow, nColumn);
		g.FillRectangle(backBrush, cellBounds);
		if (focusPen != null)
		{
			g.DrawRectangle(focusPen, cellBounds.X, cellBounds.Y, cellBounds.Width - 1, cellBounds.Height - 1);
		}
		if (value != null)
		{
			try
			{
				Image image = (((bool)value) ? _checkedBitmap : _uncheckedBitmap);
				int width = image.Width;
				int height = image.Height;
				int y = (cellBounds.Top + cellBounds.Bottom - height) / 2;
				g.DrawImageUnscaled(image, _alignment switch
				{
					HorizontalAlignment.Right => cellBounds.Right - width - 2, 
					HorizontalAlignment.Center => (cellBounds.Left + cellBounds.Right - width) / 2, 
					_ => cellBounds.Left + 2, 
				}, y);
			}
			catch (Exception ex)
			{
				g.DrawString(ex.Message, tableView.Font, Brushes.Red, cellBounds);
			}
		}
	}
}
