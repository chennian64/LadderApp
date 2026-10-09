using System.Drawing;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls.Controls;

public class DoPresetValueTableView : DataGridView
{
	private readonly string[] LineNos = new string[8] { "I", "II", "III", "Ⅳ", "VI", "VII", "VIII", "VIIII" };

	public DoPresetValueTableView()
	{
		base.DefaultCellStyle.ForeColor = Color.White;
		base.DefaultCellStyle.SelectionBackColor = Color.Empty;
	}

	public void AddRows(int nRowNo)
	{
		if (nRowNo <= LineNos.Length)
		{
			base.Rows.Add(nRowNo);
			for (int i = 0; i < nRowNo; i++)
			{
				base[0, i].Value = LineNos[i];
				base[0, i].Style.BackColor = Color.LightGray;
				base[0, i].Style.ForeColor = Color.Black;
			}
		}
	}

	protected override void OnCellMouseDoubleClick(DataGridViewCellMouseEventArgs e)
	{
		base.OnCellMouseDoubleClick(e);
		if (e.RowIndex >= 0 && e.ColumnIndex >= 1)
		{
			bool flag = bool.Parse(base[e.ColumnIndex, e.RowIndex].Value.ToString());
			if (flag)
			{
				base[e.ColumnIndex, e.RowIndex].Style.BackColor = Color.Black;
			}
			else
			{
				base[e.ColumnIndex, e.RowIndex].Style.BackColor = Color.Blue;
			}
			base[e.ColumnIndex, e.RowIndex].Value = (!flag).ToString().ToUpper();
		}
	}

	protected override void OnCellFormatting(DataGridViewCellFormattingEventArgs e)
	{
		base.OnCellFormatting(e);
		if (e.RowIndex >= 0 && e.ColumnIndex >= 1 && base[e.ColumnIndex, e.RowIndex].Selected)
		{
			e.CellStyle.SelectionBackColor = e.CellStyle.BackColor;
		}
	}

	protected override void OnCellPainting(DataGridViewCellPaintingEventArgs e)
	{
		base.OnCellPainting(e);
		if (e.RowIndex < 0 || e.ColumnIndex < 0 || !base[e.ColumnIndex, e.RowIndex].Selected)
		{
			return;
		}
		Rectangle rect = new Rectangle(e.CellBounds.X + 1, e.CellBounds.Y + 1, e.CellBounds.Width - 4, e.CellBounds.Height - 4);
		using Brush brush = new SolidBrush(base.GridColor);
		using Brush brush2 = new SolidBrush(e.CellStyle.BackColor);
		using Pen pen = new Pen(brush);
		e.Graphics.FillRectangle(brush2, e.CellBounds);
		e.Graphics.DrawLine(pen, e.CellBounds.Left, e.CellBounds.Bottom - 1, e.CellBounds.Right - 1, e.CellBounds.Bottom - 1);
		e.Graphics.DrawLine(pen, e.CellBounds.Right - 1, e.CellBounds.Top, e.CellBounds.Right - 1, e.CellBounds.Bottom);
		e.Graphics.DrawRectangle(Pens.LightBlue, rect);
		if (e.Value != null)
		{
			if (e.ColumnIndex == 0)
			{
				e.Graphics.DrawString(e.Value.ToString(), e.CellStyle.Font, Brushes.Black, e.CellBounds.X + 2, e.CellBounds.Y + 2, StringFormat.GenericDefault);
			}
			else
			{
				e.Graphics.DrawString(e.Value.ToString(), e.CellStyle.Font, Brushes.Gold, e.CellBounds.X + 2, e.CellBounds.Y + 2, StringFormat.GenericDefault);
			}
		}
		e.Handled = true;
	}
}
