using System;
using System.ComponentModel;
using System.Drawing;
using System.Windows.Forms;
using _3S.CoDeSys.PInvoke;

namespace Inovance.InoPro.InoControls;

public class ListViewEx : ListView
{
	private int _nFocusColumn = -1;

	private int _nPendingColumn = -1;

	private int _nPendingRow = -1;

	private TableView _tableView;

	private Container components;

	public TableCell FocusedCell
	{
		get
		{
			if (base.FocusedItem != null && _tableView != null && base.FocusedItem.Index >= 0 && _nFocusColumn >= 0)
			{
				return _tableView.Cells[base.FocusedItem.Index, _nFocusColumn];
			}
			return null;
		}
		set
		{
			if (base.FocusedItem != null)
			{
				base.FocusedItem.Focused = false;
				_nFocusColumn = -1;
			}
			if (value != null)
			{
				base.Items[value.Row].Focused = true;
				_nFocusColumn = value.Column;
			}
		}
	}

	public int[] SelectedRows
	{
		get
		{
			if (base.SelectedIndices != null)
			{
				int[] array = new int[base.SelectedIndices.Count];
				base.SelectedIndices.CopyTo(array, 0);
				return array;
			}
			return new int[0];
		}
		set
		{
			try
			{
				BeginUpdate();
				foreach (ListViewItem selectedItem in base.SelectedItems)
				{
					selectedItem.Selected = false;
				}
				if (value != null)
				{
					foreach (int index in value)
					{
						base.Items[index].Selected = true;
					}
				}
			}
			finally
			{
				EndUpdate();
			}
		}
	}

	public ListViewEx()
	{
		InitializeComponent();
		base.View = View.Details;
		SetStyle(ControlStyles.AllPaintingInWmPaint, value: true);
		SetStyle(ControlStyles.DoubleBuffer, value: true);
		SetStyle(ControlStyles.UserPaint, value: true);
	}

	protected override void Dispose(bool disposing)
	{
		if (disposing && components != null)
		{
			components.Dispose();
		}
		base.Dispose(disposing);
	}

	private void DrawCell(PaintEventArgs e, int nRow, int nColumn)
	{
		_tableView.Columns[nColumn].EffectiveRenderer?.Draw(e.Graphics, _tableView, nRow, nColumn);
	}

	private void InitializeComponent()
	{
		this.components = new System.ComponentModel.Container();
	}

	public bool IsFocused(int nRow, int nColumn)
	{
		if (base.FocusedItem == null)
		{
			return false;
		}
		if (base.FocusedItem.Index == nRow)
		{
			return nColumn == _nFocusColumn;
		}
		return false;
	}

	public bool IsSelected(int nRow, int nColumn)
	{
		return base.SelectedIndices.IndexOf(nRow) >= 0;
	}

	protected override void OnKeyDown(KeyEventArgs e)
	{
		base.OnKeyDown(e);
		if (_tableView == null)
		{
			return;
		}
		bool flag = false;
		switch (e.KeyCode)
		{
		case Keys.Right:
			if (_nFocusColumn < _tableView.Columns.Count - 1)
			{
				_nFocusColumn++;
				flag = true;
				e.Handled = true;
			}
			break;
		case Keys.Space:
		case Keys.F2:
			if (base.FocusedItem != null)
			{
				int index = base.FocusedItem.Index;
				if (index >= 0 && _nFocusColumn >= 0)
				{
					_tableView.BeginEdit(index, _nFocusColumn);
				}
			}
			break;
		case Keys.Left:
			if (_nFocusColumn > 0)
			{
				_nFocusColumn--;
				flag = true;
				e.Handled = true;
			}
			break;
		}
		if (!flag)
		{
			return;
		}
		if (base.FocusedItem != null)
		{
			int index2 = base.FocusedItem.Index;
			if (_nFocusColumn >= 0)
			{
				ScrollToCell(index2, _nFocusColumn);
			}
			Rectangle itemRect = GetItemRect(index2, ItemBoundsPortion.Entire);
			Invalidate(itemRect);
		}
		else
		{
			Invalidate();
		}
	}

	protected override void OnMouseDown(MouseEventArgs e)
	{
		base.OnMouseDown(e);
		_nPendingRow = -1;
		_nPendingColumn = -1;
		if (_tableView != null)
		{
			if (!_tableView.GetCellAt(e.X, e.Y, out var nRow, out var nColumn))
			{
				_nFocusColumn = -1;
				_tableView.EndEdit(bCancel: false);
				return;
			}
			int nFocusColumn = _nFocusColumn;
			_nFocusColumn = nColumn;
			ScrollToCell(nRow, nColumn);
			if (IsFocused(nRow, nFocusColumn) && e.Button == MouseButtons.Left)
			{
				_nPendingRow = nRow;
				_nPendingColumn = nColumn;
			}
			else
			{
				_tableView.EndEdit(bCancel: false);
				if (nRow < _tableView.Cells.RowCount && nColumn < _tableView.Columns.Count && _tableView.AllowOneClickEdit(nRow, nColumn))
				{
					_nPendingRow = nRow;
					_nPendingColumn = nColumn;
				}
			}
			if (_nFocusColumn != nFocusColumn)
			{
				Invalidate();
			}
		}
		else
		{
			_nFocusColumn = -1;
		}
	}

	protected override void OnMouseUp(MouseEventArgs e)
	{
		base.OnMouseUp(e);
		if (_tableView != null && _nPendingRow != -1 && _nPendingColumn != -1)
		{
			_tableView.BeginEdit(_nPendingRow, _nPendingColumn);
			_nPendingRow = -1;
			_nPendingColumn = -1;
		}
	}

	protected override void OnPaint(PaintEventArgs e)
	{
		base.OnPaint(e);
		if (_tableView == null)
		{
			return;
		}
		_tableView.UpdateColumnHeaderWidths();
		int num = 0;
		if (_tableView.Columns.Count > 0 && _tableView.Cells.RowCount > 0)
		{
			TableCell tableCell = _tableView.Cells[0, 0];
			if (tableCell != null)
			{
				num = tableCell.Bounds.Height;
			}
		}
		int num2 = ((base.TopItem != null) ? base.TopItem.Index : 0);
		int val = 0;
		int val2 = ((num != 0) ? (num2 + base.Height / num + 1) : num2);
		int val3 = _tableView.Columns.Count - 1;
		if (_tableView.GetCellAt(e.ClipRectangle.Left, e.ClipRectangle.Top, out var nRow, out var nColumn))
		{
			num2 = nRow;
			val = nColumn;
		}
		if (_tableView.GetCellAt(e.ClipRectangle.Right - 1, e.ClipRectangle.Bottom - 1, out nRow, out nColumn))
		{
			val2 = nRow;
			val3 = nColumn;
		}
		num2 = Math.Max(num2, 0);
		val = Math.Max(val, 0);
		val2 = Math.Min(val2, _tableView.Cells.RowCount - 1);
		val3 = Math.Min(val3, _tableView.Columns.Count - 1);
		for (int i = num2; i <= val2; i++)
		{
			for (int j = val; j <= val3; j++)
			{
				DrawCell(e, i, j);
			}
		}
		if (!base.GridLines)
		{
			return;
		}
		for (int k = num2; k <= val2; k++)
		{
			Rectangle cellBounds = _tableView.GetCellBounds(k, 0);
			e.Graphics.DrawLine(SystemPens.Control, 0, cellBounds.Top, base.Width, cellBounds.Top);
			if (k == val2)
			{
				e.Graphics.DrawLine(SystemPens.Control, 0, cellBounds.Bottom, base.Width, cellBounds.Bottom);
			}
		}
		if (_tableView.Cells.RowCount <= 0)
		{
			return;
		}
		for (int l = val; l <= val3; l++)
		{
			Rectangle cellBounds2 = _tableView.GetCellBounds(0, l);
			e.Graphics.DrawLine(SystemPens.Control, cellBounds2.Left, 0, cellBounds2.Left, base.Height);
			if (l == val3)
			{
				e.Graphics.DrawLine(SystemPens.Control, cellBounds2.Right, 0, cellBounds2.Right, base.Height);
			}
		}
	}

	protected override void OnSelectedIndexChanged(EventArgs e)
	{
		base.OnSelectedIndexChanged(e);
		Invalidate();
	}

	public void ScrollToCell(int nRow, int nColumn)
	{
		if (_tableView != null && _tableView.Columns.Count != 0 && _tableView.Cells.RowCount != 0)
		{
			EnsureVisible(nRow);
			Rectangle cellBounds = _tableView.GetCellBounds(nRow, nColumn);
			int left = cellBounds.Left;
			int right = cellBounds.Right;
			if (left < 0)
			{
				User32.SendMessage(base.Handle, 4116, (uint)left, 0u);
			}
			if (right > base.Width - SystemInformation.VerticalScrollBarWidth - 1)
			{
				User32.SendMessage(base.Handle, 4116, (uint)(right - base.Width + SystemInformation.VerticalScrollBarWidth + 1), 0u);
			}
		}
	}

	public void SetTableView(TableView tableView)
	{
		_tableView = tableView;
	}
}
