using System;
using System.Collections;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public class DefaultTreeTableModel : ITreeTableModel
{
	private class SentinelTreeTableNode : ITreeTableNode
	{
		private LList<ITreeTableNode> _children = new LList<ITreeTableNode>();

		private ITreeTableModel _model;

		public int ChildCount => _children.Count;

		public bool HasChildren => _children.Count > 0;

		public ITreeTableNode Parent => null;

		public SentinelTreeTableNode(ITreeTableModel model)
		{
			if (model == null)
			{
				throw new ArgumentNullException("model");
			}
			_model = model;
		}

		public int AddChild(ITreeTableNode node)
		{
			if (node == null)
			{
				throw new ArgumentNullException("node");
			}
			int count = _children.Count;
			_children.Add(node);
			TreeTableModelEventArgs e = new TreeTableModelEventArgs(null, count, node);
			_model.RaiseInserted(e);
			return count;
		}

		public void ClearChildren()
		{
			_children.Clear();
			TreeTableModelEventArgs e = new TreeTableModelEventArgs(null, -1, null);
			_model.RaiseStructureChanged(e);
		}

		public ITreeTableNode GetChild(int nIndex)
		{
			return _children[nIndex];
		}

		public int GetIndex(ITreeTableNode node)
		{
			return _children.IndexOf(node);
		}

		public object GetValue(int nColumnIndex)
		{
			throw new InvalidOperationException("Cannot query the sentinel node.");
		}

		public void InsertChild(int nIndex, ITreeTableNode node)
		{
			if (node == null)
			{
				throw new ArgumentNullException("node");
			}
			_children.Insert(nIndex, node);
			TreeTableModelEventArgs e = new TreeTableModelEventArgs(null, nIndex, node);
			_model.RaiseInserted(e);
		}

		public bool IsEditable(int nColumnIndex)
		{
			throw new InvalidOperationException("Cannot query the sentinel node.");
		}

		public void RemoveChild(ITreeTableNode node)
		{
			if (node == null)
			{
				throw new ArgumentNullException("node");
			}
			int num = _children.IndexOf(node);
			if (num >= 0)
			{
				RemoveChild(num);
			}
		}

		public void RemoveChild(int nIndex)
		{
			ITreeTableNode child = _children[nIndex];
			_children.RemoveAt(nIndex);
			TreeTableModelEventArgs e = new TreeTableModelEventArgs(null, nIndex, child);
			_model.RaiseRemoved(e);
		}

		public void SetValue(int nColumnIndex, object value)
		{
			throw new InvalidOperationException("Cannot modify the sentinel node.");
		}

		public void SwapChildren(int nIndex1, int nIndex2)
		{
			ITreeTableNode value = _children[nIndex1];
			_children[nIndex1] = _children[nIndex2];
			_children[nIndex2] = value;
		}
	}

	private LList<TreeTableViewColumn> _columns = new LList<TreeTableViewColumn>();

	private WeakMulticastDelegate _ehChanged;

	private WeakMulticastDelegate _ehColumnsChanged;

	private WeakMulticastDelegate _ehInserted;

	private WeakMulticastDelegate _ehRemoved;

	private WeakMulticastDelegate _ehStructureChanged;

	private SentinelTreeTableNode _sentinel;

	public virtual int ColumnCount => _columns.Count;

	public virtual ITreeTableNode Sentinel => _sentinel;

	public event TreeTableModelEventHandler Changed
	{
		add
		{
			_ehChanged = WeakMulticastDelegate.CombineUnique(_ehChanged, value);
		}
		remove
		{
			_ehChanged = WeakMulticastDelegate.Remove(_ehChanged, value);
		}
	}

	public event EventHandler ColumnsChanged
	{
		add
		{
			_ehColumnsChanged = WeakMulticastDelegate.CombineUnique(_ehColumnsChanged, value);
		}
		remove
		{
			_ehColumnsChanged = WeakMulticastDelegate.Remove(_ehColumnsChanged, value);
		}
	}

	public event TreeTableModelEventHandler Inserted
	{
		add
		{
			_ehInserted = WeakMulticastDelegate.CombineUnique(_ehInserted, value);
		}
		remove
		{
			_ehInserted = WeakMulticastDelegate.Remove(_ehInserted, value);
		}
	}

	public event TreeTableModelEventHandler Removed
	{
		add
		{
			_ehRemoved = WeakMulticastDelegate.CombineUnique(_ehRemoved, value);
		}
		remove
		{
			_ehRemoved = WeakMulticastDelegate.Remove(_ehRemoved, value);
		}
	}

	public event TreeTableModelEventHandler StructureChanged
	{
		add
		{
			_ehStructureChanged = WeakMulticastDelegate.CombineUnique(_ehStructureChanged, value);
		}
		remove
		{
			_ehStructureChanged = WeakMulticastDelegate.Remove(_ehStructureChanged, value);
		}
	}

	public DefaultTreeTableModel()
	{
		_sentinel = new SentinelTreeTableNode(this);
	}

	public virtual int AddColumn(string stName, HorizontalAlignment alignment, ITreeTableViewRenderer renderer, ITreeTableViewEditor editor, bool bEditable)
	{
		TreeTableViewColumn item = new TreeTableViewColumn(stName, alignment, renderer, editor, bEditable);
		_columns.Add(item);
		RaiseColumnsChanged();
		return _columns.Count;
	}

	public virtual int AddRootNode(ITreeTableNode node)
	{
		return _sentinel.AddChild(node);
	}

	public virtual void ClearRootNodes()
	{
		_sentinel.ClearChildren();
	}

	public TreeTableViewColumn GetColumn(int nColumnIndex)
	{
		return _columns[nColumnIndex];
	}

	public virtual HorizontalAlignment GetColumnAlignment(int nColumnIndex)
	{
		return GetColumn(nColumnIndex).Alignment;
	}

	public virtual ITreeTableViewEditor GetColumnEditor(int nColumnIndex)
	{
		return GetColumn(nColumnIndex).Editor;
	}

	public virtual string GetColumnName(int nColumnIndex)
	{
		return GetColumn(nColumnIndex).Name;
	}

	public virtual ITreeTableViewRenderer GetColumnRenderer(int nColumnIndex)
	{
		return GetColumn(nColumnIndex).Renderer;
	}

	public virtual void InsertColumn(int nColumnIndex, string stName, HorizontalAlignment alignment, ITreeTableViewRenderer renderer, ITreeTableViewEditor editor, bool bEditable)
	{
		TreeTableViewColumn item = new TreeTableViewColumn(stName, alignment, renderer, editor, bEditable);
		_columns.Insert(nColumnIndex, item);
		RaiseColumnsChanged();
	}

	public virtual void InsertRootNode(int nIndex, ITreeTableNode node)
	{
		_sentinel.InsertChild(nIndex, node);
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

	public virtual bool IsColumnEditable(int nColumnIndex)
	{
		return GetColumn(nColumnIndex).Editable;
	}

	public virtual void RaiseChanged(TreeTableModelEventArgs e)
	{
		if (_ehChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehChanged.Invoke(args);
		}
	}

	public virtual void RaiseColumnsChanged()
	{
		if (_ehColumnsChanged != null)
		{
			object[] args = new object[2]
			{
				this,
				EventArgs.Empty
			};
			_ehColumnsChanged.Invoke(args);
		}
	}

	public virtual void RaiseInserted(TreeTableModelEventArgs e)
	{
		if (_ehInserted != null)
		{
			object[] args = new object[2] { this, e };
			_ehInserted.Invoke(args);
		}
	}

	public virtual void RaiseRemoved(TreeTableModelEventArgs e)
	{
		if (_ehRemoved != null)
		{
			object[] args = new object[2] { this, e };
			_ehRemoved.Invoke(args);
		}
	}

	public virtual void RaiseStructureChanged(TreeTableModelEventArgs e)
	{
		if (_ehStructureChanged != null)
		{
			object[] args = new object[2] { this, e };
			_ehStructureChanged.Invoke(args);
		}
	}

	public virtual void RemoveColumn(int nColumnIndex)
	{
		_columns.RemoveAt(nColumnIndex);
		RaiseColumnsChanged();
	}

	public virtual void RemoveRootNode(ITreeTableNode node)
	{
		_sentinel.RemoveChild(node);
	}

	public virtual void RemoveRootNode(int nIndex)
	{
		_sentinel.RemoveChild(nIndex);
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
