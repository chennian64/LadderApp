using System;
using System.Drawing;
using System.Drawing.Text;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public abstract class StringBaseTableCellRenderer : BaseTableCellRenderer
{
	private StringFormat _format = new StringFormat(StringFormat.GenericTypographic);

	public StringBaseTableCellRenderer(HorizontalAlignment alignment)
	{
		switch (alignment)
		{
		case HorizontalAlignment.Right:
			_format.Alignment = StringAlignment.Far;
			break;
		case HorizontalAlignment.Center:
			_format.Alignment = StringAlignment.Center;
			break;
		default:
			_format.Alignment = StringAlignment.Near;
			break;
		}
		_format.HotkeyPrefix = HotkeyPrefix.None;
		_format.LineAlignment = StringAlignment.Center;
		_format.Trimming = StringTrimming.EllipsisCharacter;
	}

	protected abstract string ConvertValue(object value);

	public override void Draw(Graphics g, TableView tableView, int nRow, int nColumn)
	{
		TableCell tableCell = tableView.Cells[nRow, nColumn];
		Rectangle cellBounds = tableView.GetCellBounds(nRow, nColumn);
		if (tableCell == null)
		{
			return;
		}
		object value = tableCell.Value;
		Font font = tableCell.Font;
		Brush brush = new SolidBrush(tableCell.ForeColor);
		Brush backBrush = GetBackBrush(tableView, nRow, nColumn);
		Pen focusPen = GetFocusPen(tableView, nRow, nColumn);
		if (font == null)
		{
			font = tableView.Font;
		}
		g.FillRectangle(backBrush, cellBounds);
		if (focusPen != null)
		{
			g.DrawRectangle(focusPen, cellBounds.X, cellBounds.Y, cellBounds.Width - 1, cellBounds.Height - 1);
		}
		if (value != null)
		{
			try
			{
				string s = ConvertValue(value);
				g.DrawString(s, font, brush, cellBounds, _format);
			}
			catch (Exception ex)
			{
				g.DrawString(ex.Message, font, Brushes.Red, cellBounds, _format);
			}
		}
	}
}
