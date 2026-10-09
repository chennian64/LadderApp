using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLILTextCell : NWLTextCell
{
	private int _iLineNum;

	public int LineNum
	{
		get
		{
			return _iLineNum;
		}
		set
		{
			_iLineNum = value;
		}
	}

	protected override void OnPaintCellLayer(PaintEventArgs e)
	{
		Color foreColor = base.ForeColor;
		Color color = ((!(base.BackColor == Color.Transparent)) ? (base.Selected ? Color.FromArgb(247, 226, 234) : base.BackColor) : Color.Transparent);
		InitFormat();
		Brush brush = PaintObjects.GetBrush(foreColor);
		if (base.Control.Parent is NWLEditor && ((NWLEditor)base.Control.Parent).CellUnderMouse == this)
		{
			e.Graphics.FillRectangle(Brushes.LightGray, base.AbsoluteBounds);
		}
		else
		{
			e.Graphics.FillRectangle(PaintObjects.GetBrush(color), base.AbsoluteBounds);
		}
		e.Graphics.DrawString(base.Text, base.Font, brush, base.AbsoluteBounds, _format);
		Color color2 = Color.Transparent;
		if (_bAdded)
		{
			color2 = Color.Green;
		}
		else if (_bDeleted)
		{
			color2 = Color.Blue;
		}
		else if (_bChanged)
		{
			color2 = Color.Red;
		}
		else if (_bAccepted)
		{
			color2 = Color.Gold;
		}
		if (color2 != Color.Transparent)
		{
			Rectangle absoluteBounds = base.AbsoluteBounds;
			absoluteBounds.Inflate(0, -1);
			e.Graphics.DrawRectangle(PaintObjects.GetThickPen(color2), absoluteBounds);
		}
		if (base.Focused)
		{
			Rectangle absoluteBounds2 = base.AbsoluteBounds;
			absoluteBounds2.Inflate(-1, -1);
			ControlPaint.DrawFocusRectangle(e.Graphics, absoluteBounds2, foreColor, color);
		}
		DrawMessageIndication(e.Graphics);
	}

	protected override void OnInlineTextBoxKeyDown(object sender, KeyEventArgs e)
	{
		NWLEditor nWLEditor = (sender as Control).Parent.Parent.Parent as NWLEditor;
		if (e.KeyCode == Keys.Return && e.Control)
		{
			EndEdit(bCancel: false);
			LList<string> lList = new LList<string>();
			nWLEditor.GetSelectionAsArgument(lList);
			lList.Insert(0, Pos.Down.ToString());
			nWLEditor.InsertILLine(lList.ToArray());
		}
		else if (e.KeyCode == Keys.Down)
		{
			if (!_bMultiLine || base.SelectionLength != 0 || _textEditor.Text.IndexOf("\r\n", base.SelectionStart) < 0)
			{
				EndEdit(bCancel: false);
				nWLEditor.MoveDown();
			}
		}
		else if (e.KeyCode == Keys.Up)
		{
			if (!_bMultiLine || base.SelectionLength != 0 || _textEditor.Text.IndexOf("\r\n", base.SelectionStart) == _textEditor.Text.IndexOf("\r\n"))
			{
				EndEdit(bCancel: false);
				nWLEditor.MoveUp();
			}
		}
		else if (e.KeyCode == Keys.Tab && !e.Shift)
		{
			EndEdit(bCancel: false);
			nWLEditor.MoveRight();
		}
		else if (e.KeyCode == Keys.Tab && e.Shift)
		{
			EndEdit(bCancel: false);
			nWLEditor.MoveLeft();
		}
		else if (e.KeyCode == Keys.Left)
		{
			if (base.SelectionStart == 0)
			{
				EndEdit(bCancel: false);
				nWLEditor.MoveLeft();
			}
		}
		else if (e.KeyCode == Keys.Right)
		{
			if (base.SelectionStart + base.SelectionLength == base.TextLength)
			{
				EndEdit(bCancel: false);
				nWLEditor.MoveRight();
			}
		}
		else if (e.KeyCode == Keys.Prior && !e.Control && !e.Shift)
		{
			EndEdit(bCancel: false);
			nWLEditor.PageUp();
		}
		else if (e.KeyCode == Keys.Next && !e.Control && !e.Shift)
		{
			EndEdit(bCancel: false);
			nWLEditor.PageDown();
		}
		else if (e.KeyCode == Keys.Home && e.Control && !e.Shift)
		{
			EndEdit(bCancel: false);
			nWLEditor.BeginOfDocument();
		}
		else if (e.KeyCode == Keys.End && e.Control && !e.Shift)
		{
			EndEdit(bCancel: false);
			nWLEditor.EndOfDocument();
		}
	}
}
