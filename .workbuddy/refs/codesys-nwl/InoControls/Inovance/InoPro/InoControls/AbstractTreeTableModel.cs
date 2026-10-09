using System;
using System.Collections;
using System.Windows.Forms;
using _3S.CoDeSys.Utilities;

namespace Inovance.InoPro.InoControls;

public abstract class AbstractTreeTableModel : ITreeTableModel
{
	private DefaultTreeTableModel _defaultModel = new DefaultTreeTableModel();

	private WeakMulticastDelegate _ehChanged;

	private WeakMulticastDelegate _ehColumnsChanged;

	private WeakMulticastDelegate _ehInserted;

	private WeakMulticastDelegate _ehRemoved;

	private WeakMulticastDelegate _ehStructureChanged;

	public int ColumnCount => _defaultModel.ColumnCount;

	public ITreeTableNode Sentinel => _defaultModel.Sentinel;

	protected DefaultTreeTableModel UnderlyingModel => _defaultModel;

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

	public AbstractTreeTableModel()
	{
		_defaultModel.Changed += OnChanged;
		_defaultModel.ColumnsChanged += OnColumnsChanged;
		_defaultModel.Inserted += OnInserted;
		_defaultModel.Removed += OnRemoved;
		_defaultModel.StructureChanged += OnStructureChanged;
	}

	public TreeTableViewColumn GetColumn(int nColumnIndex)
	{
		return _defaultModel.GetColumn(nColumnIndex);
	}

	public HorizontalAlignment GetColumnAlignment(int nColumnIndex)
	{
		return _defaultModel.GetColumnAlignment(nColumnIndex);
	}

	public ITreeTableViewEditor GetColumnEditor(int nColumnIndex)
	{
		return _defaultModel.GetColumnEditor(nColumnIndex);
	}

	public string GetColumnName(int nColumnIndex)
	{
		return _defaultModel.GetColumnName(nColumnIndex);
	}

	public ITreeTableViewRenderer GetColumnRenderer(int nColumnIndex)
	{
		return _defaultModel.GetColumnRenderer(nColumnIndex);
	}

	public bool IsColumnEditable(int nColumnIndex)
	{
		return _defaultModel.IsColumnEditable(nColumnIndex);
	}

	private void OnChanged(object sender, TreeTableModelEventArgs e)
	{
		RaiseChanged(e);
	}

	private void OnColumnsChanged(object sender, EventArgs e)
	{
		RaiseColumnsChanged();
	}

	private void OnInserted(object sender, TreeTableModelEventArgs e)
	{
		RaiseInserted(e);
	}

	private void OnRemoved(object sender, TreeTableModelEventArgs e)
	{
		RaiseRemoved(e);
	}

	private void OnStructureChanged(object sender, TreeTableModelEventArgs e)
	{
		RaiseStructureChanged(e);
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

	public void Sort(ITreeTableNode rootNode, bool bRecursive, IComparer comparer)
	{
		_defaultModel.Sort(rootNode, bRecursive, comparer);
	}
}
