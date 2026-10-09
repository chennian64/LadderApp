using System;
using _3S.CoDeSys.Controls.Controls;
using _3S.CoDeSys.Utilities;

namespace _3S.CoDeSys.SFCEditor;

internal abstract class AbstractShowPropertyNode : ITreeTableNode
{
	protected ShowPropertiesTreeModel _model;

	protected AbstractShowPropertyNode _parent;

	protected string _stDisplayName;

	private LList<ITreeTableNode> _childNodes = new LList<ITreeTableNode>();

	public abstract bool IsCategory { get; }

	public virtual string Class
	{
		get
		{
			AbstractShowPropertyNode abstractShowPropertyNode = _parent;
			string text = null;
			while (abstractShowPropertyNode != null && text == null)
			{
				text = abstractShowPropertyNode.Class;
				abstractShowPropertyNode = abstractShowPropertyNode.Parent as AbstractShowPropertyNode;
			}
			return text;
		}
	}

	public bool HasChildren => _childNodes.Count > 0;

	public int ChildCount => _childNodes.Count;

	public ITreeTableNode Parent => _parent;

	public AbstractShowPropertyNode(ShowPropertiesTreeModel model, AbstractShowPropertyNode parent, string stDisplayName)
	{
		_model = model;
		_parent = parent;
		_stDisplayName = stDisplayName;
	}

	public void AddChild(AbstractShowPropertyNode childNode)
	{
		if (childNode == null)
		{
			throw new ArgumentNullException("childNode");
		}
		_childNodes.Add(childNode);
		int nChildIndex = _childNodes.Count - 1;
		_model.RaiseInserted(new TreeTableModelEventArgs(this, nChildIndex, childNode));
	}

	public ITreeTableNode GetChild(int nIndex)
	{
		return _childNodes[nIndex];
	}

	public int GetIndex(ITreeTableNode node)
	{
		return _childNodes.IndexOf(node);
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
		ITreeTableNode value = _childNodes[nIndex1];
		_childNodes[nIndex1] = _childNodes[nIndex2];
		_childNodes[nIndex2] = value;
	}

	public virtual bool IsEditable(int nColumnIndex)
	{
		return false;
	}

	public virtual object GetValue(int nColumnIndex)
	{
		return nColumnIndex switch
		{
			0 => new MyIconLabelTreeTableViewCellData(null, _stDisplayName, IsCategory), 
			1 => new MyCheckBoxTreeTableViewCellData(bChecked: false, bHidden: true, IsCategory), 
			2 => new MyCheckBoxTreeTableViewCellData(bChecked: false, bHidden: true, IsCategory), 
			_ => string.Empty, 
		};
	}

	public virtual void SetValue(int nColumnIndex, object value)
	{
	}

	public virtual void Flush()
	{
		foreach (AbstractShowPropertyNode childNode in _childNodes)
		{
			childNode.Flush();
		}
	}
}
