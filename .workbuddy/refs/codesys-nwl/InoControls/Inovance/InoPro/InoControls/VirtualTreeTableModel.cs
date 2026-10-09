using System;
using System.Collections;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class VirtualTreeTableModel : ITreeTableModel
{
	private class SentinelTreeTableNode : ITreeTableNode
	{
		private ITreeTableNode[] _children;

		public int ChildCount
		{
			get
			{
				if (_children == null)
				{
					return 0;
				}
				return _children.Length;
			}
		}

		public bool HasChildren
		{
			get
			{
				if (_children != null)
				{
					return _children.Length != 0;
				}
				return false;
			}
		}

		public ITreeTableNode Parent => null;

		internal SentinelTreeTableNode(ITreeTableNode[] children)
		{
			_children = ((children != null) ? ((ITreeTableNode[])children.Clone()) : null);
		}

		public ITreeTableNode GetChild(int nIndex)
		{
			if (_children == null)
			{
				throw new ArgumentOutOfRangeException("nIndex");
			}
			return _children[nIndex];
		}

		public int GetIndex(ITreeTableNode node)
		{
			if (_children == null)
			{
				return -1;
			}
			return Array.IndexOf(_children, node);
		}

		public object GetValue(int nColumnIndex)
		{
			throw new InvalidOperationException("Cannot query the sentinel node.");
		}

		public bool IsEditable(int nColumnIndex)
		{
			throw new InvalidOperationException("Cannot query the sentinel node.");
		}

		public void SetValue(int nColumnIndex, object value)
		{
			throw new InvalidOperationException("Cannot query the sentinel node.");
		}

		public void SwapChildren(int nIndex1, int nIndex2)
		{
			ITreeTableNode treeTableNode = _children[nIndex1];
			_children[nIndex1] = _children[nIndex2];
			_children[nIndex2] = treeTableNode;
		}
	}

	private LList<TreeTableViewColumn> _columns = new LList<TreeTableViewColumn>();

	private SentinelTreeTableNode _sentinel = new SentinelTreeTableNode(new ITreeTableNode[0]);

	public int ColumnCount => _columns.Count;

	public ITreeTableNode Sentinel => _sentinel;

	public event TreeTableModelEventHandler Changed;

	public event EventHandler ColumnsChanged;

	public event TreeTableModelEventHandler Inserted;

	public event TreeTableModelEventHandler Removed;

	public event TreeTableModelEventHandler StructureChanged;

	public virtual int AddColumn(string stName, HorizontalAlignment alignment, ITreeTableViewRenderer renderer, ITreeTableViewEditor editor, bool bEditable)
	{
		TreeTableViewColumn item = new TreeTableViewColumn(stName, alignment, renderer, editor, bEditable);
		_columns.Add(item);
		RaiseColumnsChanged();
		return _columns.Count - 1;
	}

	public HorizontalAlignment GetColumnAlignment(int nColumnIndex)
	{
		return _columns[nColumnIndex].Alignment;
	}

	public ITreeTableViewEditor GetColumnEditor(int nColumnIndex)
	{
		return _columns[nColumnIndex].Editor;
	}

	public string GetColumnName(int nColumnIndex)
	{
		return _columns[nColumnIndex].Name;
	}

	public ITreeTableViewRenderer GetColumnRenderer(int nColumnIndex)
	{
		return _columns[nColumnIndex].Renderer;
	}

	public virtual void InsertColumn(int nColumnIndex, string stName, HorizontalAlignment alignment, ITreeTableViewRenderer renderer, ITreeTableViewEditor editor, bool bEditable)
	{
		TreeTableViewColumn item = new TreeTableViewColumn(stName, alignment, renderer, editor, bEditable);
		_columns.Insert(nColumnIndex, item);
		RaiseColumnsChanged();
	}

	private bool InternalSort(ITreeTableNode rootNode, bool bRecursive, IComparer comparer)
	{
		bool flag = false;
		if (rootNode.ChildCount > 0)
		{
			if (SortUtil.QuickSort(rootNode, comparer, 0, rootNode.ChildCount - 1))
			{
				flag = true;
			}
			if (!bRecursive)
			{
				return flag;
			}
			for (int i = 0; i < rootNode.ChildCount; i++)
			{
				ITreeTableNode child = rootNode.GetChild(i);
				flag |= InternalSort(child, bRecursive: true, comparer);
			}
		}
		return flag;
	}

	public bool IsColumnEditable(int nColumnIndex)
	{
		return false;
	}

	protected virtual void OnChanged(TreeTableModelEventArgs e)
	{
		if (this.Changed != null)
		{
			this.Changed(this, e);
		}
	}

	protected virtual void OnColumnsChanged(EventArgs e)
	{
		if (this.ColumnsChanged != null)
		{
			this.ColumnsChanged(this, e);
		}
	}

	protected virtual void OnInserted(TreeTableModelEventArgs e)
	{
		if (this.Inserted != null)
		{
			this.Inserted(this, e);
		}
	}

	protected virtual void OnRemoved(TreeTableModelEventArgs e)
	{
		if (this.Removed != null)
		{
			this.Removed(this, e);
		}
	}

	protected virtual void OnStructureChanged(TreeTableModelEventArgs e)
	{
		if (this.StructureChanged != null)
		{
			this.StructureChanged(this, e);
		}
	}

	public void RaiseChanged(TreeTableModelEventArgs e)
	{
		throw new InvalidOperationException("Instances of ImmutableTreeTableModel cannot be modified.");
	}

	public void RaiseColumnsChanged()
	{
		OnColumnsChanged(EventArgs.Empty);
	}

	public void RaiseInserted(TreeTableModelEventArgs e)
	{
		throw new InvalidOperationException("Instances of ImmutableTreeTableModel cannot be modified.");
	}

	public void RaiseRemoved(TreeTableModelEventArgs e)
	{
		throw new InvalidOperationException("Instances of ImmutableTreeTableModel cannot be modified.");
	}

	public void RaiseStructureChanged(TreeTableModelEventArgs e)
	{
		OnStructureChanged(e);
	}

	public virtual void RemoveColumn(int nColumnIndex)
	{
		_columns.RemoveAt(nColumnIndex);
		RaiseColumnsChanged();
	}

	public void SetRootNodes(ITreeTableNode[] nodes)
	{
		_sentinel = new SentinelTreeTableNode(nodes);
		TreeTableModelEventArgs e = new TreeTableModelEventArgs(null, -1, null);
		RaiseStructureChanged(e);
	}

	public void Sort(ITreeTableNode rootNode, bool bRecursive, IComparer comparer)
	{
		if (rootNode == null)
		{
			rootNode = _sentinel;
		}
		if (comparer == null)
		{
			comparer = SortUtil.DEFAULT_COMPARER;
		}
		if (InternalSort(rootNode, bRecursive, comparer))
		{
			TreeTableModelEventArgs e = new TreeTableModelEventArgs((rootNode != _sentinel) ? rootNode : null, -1, null);
			RaiseStructureChanged(e);
		}
	}
}
