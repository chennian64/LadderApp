using System;
using System.Windows.Forms;
using _3S.CoDeSys.Controls.Controls;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal class ColumnWidthPreservingTreeTable : TreeTableView, IColumnWidthPreservingTreeTable
{
	private int[] _nColumnWidths;

	private bool _bInUpdateColumnWidths;

	public ColumnWidthPreservingTreeTable()
	{
		base.KeepColumnWidthsAdjusted = false;
		base.ColumnWidthChanged += OnTreeTableViewColumnWidthChanged;
		base.AfterEdit += _tblAlarms_AfterEdit;
	}

	public int GetColumnWidth(int nColumnIndex)
	{
		int result = -1;
		if (_nColumnWidths != null && nColumnIndex < _nColumnWidths.Length)
		{
			result = _nColumnWidths[nColumnIndex];
		}
		return result;
	}

	private void OnTreeTableViewColumnWidthChanged(object sender, EventArgs e)
	{
		if (!_bInUpdateColumnWidths && (Control.MouseButtons & MouseButtons.Left) != 0)
		{
			_nColumnWidths = new int[base.Columns.Count];
			for (int i = 0; i < _nColumnWidths.Length; i++)
			{
				_nColumnWidths[i] = base.Columns[i].Width;
			}
		}
	}

	private void _tblAlarms_AfterEdit(object sender, TreeTableViewEditEventArgs e)
	{
		try
		{
			_bInUpdateColumnWidths = true;
			if (_nColumnWidths == null || _nColumnWidths.Length == 0)
			{
				return;
			}
			for (int i = 0; i < _nColumnWidths.Length; i++)
			{
				if (i < base.Columns.Count)
				{
					base.Columns[i].Width = _nColumnWidths[i];
				}
			}
		}
		finally
		{
			_bInUpdateColumnWidths = false;
		}
	}

	private void InitializeComponent()
	{
		base.SuspendLayout();
		base.Name = "ColumnWidthPreservingTreeTable";
		base.ResumeLayout(false);
	}

	internal bool HasModel(AbstractTreeTableModel treeTableModel)
	{
		return base.Model.Equals(treeTableModel);
	}
}
