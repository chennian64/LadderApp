using System;
using System.Collections;
using System.Windows.Forms;

namespace Inovance.InoPro.InoControls;

public interface ITreeTableModel
{
	int ColumnCount { get; }

	ITreeTableNode Sentinel { get; }

	event TreeTableModelEventHandler Changed;

	event EventHandler ColumnsChanged;

	event TreeTableModelEventHandler Inserted;

	event TreeTableModelEventHandler Removed;

	event TreeTableModelEventHandler StructureChanged;

	HorizontalAlignment GetColumnAlignment(int nColumnIndex);

	ITreeTableViewEditor GetColumnEditor(int nColumnIndex);

	string GetColumnName(int nColumnIndex);

	ITreeTableViewRenderer GetColumnRenderer(int nColumnIndex);

	bool IsColumnEditable(int nColumnIndex);

	void RaiseChanged(TreeTableModelEventArgs e);

	void RaiseColumnsChanged();

	void RaiseInserted(TreeTableModelEventArgs e);

	void RaiseRemoved(TreeTableModelEventArgs e);

	void RaiseStructureChanged(TreeTableModelEventArgs e);

	void Sort(ITreeTableNode rootNode, bool bRecursive, IComparer comparer);
}
