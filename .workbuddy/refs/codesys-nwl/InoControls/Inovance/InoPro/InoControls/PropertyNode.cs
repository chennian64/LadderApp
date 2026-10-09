using System;
using System.Collections;

namespace Inovance.InoPro.InoControls;

public class PropertyNode : IPropertyNode6, IPropertyNode5, IPropertyNode4, IPropertyNode3, IPropertyNode2, IPropertyNode, ITreeTableNode
{
	private ArrayList _childNodes;

	private int _iAdditionalFlag;

	private string _id;

	private int _iSortFlag;

	protected PropertyModel _model;

	private PropertyNode _parent;

	private IPropertyItem _propertyItem;

	private string _stUniqueId;

	public const long AllowNodeValueTypeChange = 2L;

	public const int COLUMNINDEX_DATA = 1;

	public const int COLUMNINDEX_DESCRIPTION = 0;

	public const int DEFAULT_SORT_FLAG = 100000;

	public const long RaiseValueChangedOnlyIfValueHasChanged = 1L;

	public int AdditionalFlag
	{
		get
		{
			return _iAdditionalFlag;
		}
		set
		{
			_iAdditionalFlag = value;
		}
	}

	public int ChildCount
	{
		get
		{
			if (_childNodes != null)
			{
				return _childNodes.Count;
			}
			return 0;
		}
	}

	public bool HasChildren => ChildCount > 0;

	public string Id
	{
		get
		{
			return _id;
		}
		set
		{
			_id = value;
		}
	}

	public int Index => Parent?.GetIndex(this) ?? _model.Sentinel.GetIndex(this);

	public ITreeTableNode Parent => _parent;

	public IPropertyNode ParentNode
	{
		get
		{
			return _parent;
		}
		set
		{
			_parent = (PropertyNode)value;
		}
	}

	public string Path
	{
		get
		{
			string text = _propertyItem.Name;
			for (PropertyNode propertyNode = _parent; propertyNode != null; propertyNode = propertyNode.Parent as PropertyNode)
			{
				if (propertyNode.PropertyItem.Name.Length > 0 && propertyNode.Parent != null)
				{
					text = propertyNode.PropertyItem.Name + "." + text;
				}
			}
			return text;
		}
	}

	public IPropertyItem PropertyItem
	{
		get
		{
			return _propertyItem;
		}
		set
		{
			_propertyItem = (IPropertyItem)value.Clone();
		}
	}

	public int SortFlag
	{
		get
		{
			return _iSortFlag;
		}
		set
		{
			_iSortFlag = value;
		}
	}

	public string UniqueId
	{
		get
		{
			return _stUniqueId;
		}
		set
		{
			_stUniqueId = value;
		}
	}

	public PropertyNode()
	{
		_id = string.Empty;
		_stUniqueId = string.Empty;
		_iSortFlag = 100000;
		_childNodes = new ArrayList();
	}

	public PropertyNode(PropertyModel model, PropertyNode parent, IPropertyItem propertyItem, string id)
		: this(model, parent, propertyItem, id, 100000)
	{
	}

	public PropertyNode(PropertyModel model, PropertyNode parent, IPropertyItem propertyItem, string id, int iSortFlag)
	{
		_id = string.Empty;
		_stUniqueId = string.Empty;
		_iSortFlag = 100000;
		if (propertyItem == null)
		{
			throw new ArgumentNullException("propertyItem");
		}
		_model = model;
		_parent = parent;
		_propertyItem = (IPropertyItem)propertyItem.Clone();
		_id = id;
		_iSortFlag = iSortFlag;
		_childNodes = new ArrayList();
	}

	public void AppendChild(IPropertyNode node)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		node.ParentNode = this;
		if (!(node is ITreeTableNode node2))
		{
			throw new ArgumentException("The specified node must be a ITreeTableNode.");
		}
		_childNodes.Insert(ChildCount, node);
		if (_model != null)
		{
			_model.RaiseInserted(node2);
		}
	}

	private TreeTableModelEventArgs CreateEventArgs()
	{
		return new TreeTableModelEventArgs(Parent, Index, this);
	}

	public PropertyNode FindChildNodeByPath(string stPath)
	{
		PropertyNode propertyNode = null;
		if (HasChildren && !stPath.Equals(PropertyItem.Name))
		{
			for (int i = 0; i < ChildCount; i++)
			{
				if (PropertyItem.Name.Length > 0)
				{
					int num = stPath.IndexOf(PropertyItem.Name);
					if (num >= 0)
					{
						string stPath2 = stPath.Substring(num + PropertyItem.Name.Length + 1);
						propertyNode = ((PropertyNode)_childNodes[i]).FindChildNodeByPath(stPath2);
					}
				}
				else
				{
					propertyNode = ((PropertyNode)_childNodes[i]).FindChildNodeByPath(stPath);
				}
				if (propertyNode != null)
				{
					return propertyNode;
				}
			}
			return propertyNode;
		}
		if (stPath.Equals(PropertyItem.Name))
		{
			return this;
		}
		return propertyNode;
	}

	public ITreeTableNode GetChild(int nIndex)
	{
		return (ITreeTableNode)_childNodes[nIndex];
	}

	public IPropertyNode GetChild(string stName)
	{
		foreach (PropertyNode childNode in _childNodes)
		{
			if (childNode.PropertyItem.Name.Equals(stName))
			{
				return childNode;
			}
		}
		return null;
	}

	public int GetIndex(ITreeTableNode node)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		if (node is PropertyNode)
		{
			return _childNodes.IndexOf(node);
		}
		return -1;
	}

	public object GetValue(int nColumnIndex)
	{
		switch (nColumnIndex)
		{
		default:
			throw new ArgumentOutOfRangeException("nColumnIndex");
		case 0:
			return _propertyItem.Name;
		case 1:
			if (_propertyItem.ObjectWrapper != null)
			{
				return _propertyItem.ObjectWrapper.StandardObject;
			}
			if (_propertyItem.DataObject != null)
			{
				return _propertyItem.DataObject;
			}
			return string.Empty;
		}
	}

	public void InsertChild(int nIndex, PropertyNode node)
	{
		if (node == null)
		{
			throw new ArgumentNullException("node");
		}
		node.ParentNode = this;
		_childNodes.Insert(nIndex, node);
		if (_model != null)
		{
			_model.RaiseInserted(node);
		}
	}

	private bool IsAllowedObjectForObjectWrapper(object value)
	{
		if (value == null)
		{
			throw new ArgumentNullException("value");
		}
		if (_propertyItem.ObjectWrapper.StandardObject.GetType() == value.GetType())
		{
			return true;
		}
		if (_propertyItem.ObjectWrapper is IPropertyObjectWrapper2 propertyObjectWrapper)
		{
			return propertyObjectWrapper.IsAllowedValueObject(value);
		}
		return false;
	}

	public bool IsEditable(int nColumnIndex)
	{
		switch (nColumnIndex)
		{
		default:
			throw new ArgumentOutOfRangeException("nColumnIndex");
		case 0:
			return false;
		case 1:
			if (_propertyItem.Type == PropertyType.CATEGORY)
			{
				return false;
			}
			return _propertyItem.Access == PropertyAccess.WRITE_ACCESS;
		}
	}

	private bool IsObjectChanged(object valueOrg, object valueNew, bool forceAllowChangedType)
	{
		if (valueOrg == null || valueNew == null)
		{
			if (valueOrg == null && valueNew == null)
			{
				return false;
			}
			return true;
		}
		if (valueOrg.GetType() != valueNew.GetType())
		{
			if (!forceAllowChangedType)
			{
				return (long)((ulong)_iAdditionalFlag & 2uL) > 0L;
			}
			return true;
		}
		if (((ulong)_iAdditionalFlag & 1uL) == 0L)
		{
			return true;
		}
		_ = valueNew is string;
		return !object.Equals(valueOrg, valueNew);
	}

	public void OnDialogClosed()
	{
		_model.OnDialogClosed(new PropertyModelEventArgs(null, null));
	}

	public void RaiseValueChanged(bool bUpdateProvider)
	{
		_model.RaiseValueChanged(CreateEventArgs(), bUpdateProvider);
	}

	public void RemoveAllChilds()
	{
		if (ChildCount > 0)
		{
			_childNodes.Clear();
		}
	}

	public void SetValue(int nColumnIndex, object value)
	{
		switch (nColumnIndex)
		{
		case 0:
			throw new InvalidOperationException("This node is read-only.");
		default:
			throw new ArgumentOutOfRangeException("nColumnIndex");
		case 1:
			if (value == null)
			{
				throw new ArgumentNullException("value");
			}
			if (_propertyItem.Type == PropertyType.CATEGORY)
			{
				break;
			}
			if (_propertyItem.ObjectWrapper != null)
			{
				if (IsAllowedObjectForObjectWrapper(value) && IsObjectChanged(_propertyItem.ObjectWrapper.StandardObject, value, forceAllowChangedType: true))
				{
					_propertyItem.ObjectWrapper.StandardObject = value;
					RaiseValueChanged(bUpdateProvider: true);
				}
			}
			else if (value is string && (string)value == "UGLYHACK_RaisePropertiesChanged_{6490893A-F058-4F9C-93A6-179A743A27E5}")
			{
				_propertyItem.DataObject = value;
				RaiseValueChanged(bUpdateProvider: true);
			}
			else if (IsObjectChanged(_propertyItem.DataObject, value, forceAllowChangedType: false))
			{
				_propertyItem.DataObject = value;
				RaiseValueChanged(bUpdateProvider: true);
			}
			break;
		}
	}

	public void SwapChildren(int nIndex1, int nIndex2)
	{
	}
}
