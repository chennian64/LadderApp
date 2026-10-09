using System;

namespace Inovance.InoPro.InoControls;

public class PropertyItem : IPropertyItem, ICloneable
{
	private PropertyAccess _access;

	private string _category;

	private object _dataObject;

	private ITreeTableViewEditorFactory _editorFactory;

	private Guid _editorGuid;

	private string _lowerBound;

	private ITreeTableViewRendererFactory _rendererFactory;

	private Guid _rendererGuid;

	private string _stDescription;

	private string _stName;

	private object _tag;

	private PropertyType _type;

	private string _upperBound;

	private IPropertyObjectWrapper _wrapper;

	public PropertyAccess Access
	{
		get
		{
			return _access;
		}
		set
		{
			_access = value;
		}
	}

	public string Category
	{
		get
		{
			return _category;
		}
		set
		{
			_category = value;
		}
	}

	public object DataObject
	{
		get
		{
			return _dataObject;
		}
		set
		{
			_dataObject = value;
		}
	}

	public string Description
	{
		get
		{
			return _stDescription;
		}
		set
		{
			_stDescription = value;
		}
	}

	public ITreeTableViewEditorFactory EditorFactory
	{
		get
		{
			return _editorFactory;
		}
		set
		{
			_editorFactory = value;
		}
	}

	public Guid EditorGuid
	{
		get
		{
			return _editorGuid;
		}
		set
		{
			_editorGuid = value;
		}
	}

	public string LowerBound
	{
		get
		{
			return _lowerBound;
		}
		set
		{
			_lowerBound = value;
		}
	}

	public string Name
	{
		get
		{
			return _stName;
		}
		set
		{
			_stName = value;
		}
	}

	public IPropertyObjectWrapper ObjectWrapper
	{
		get
		{
			return _wrapper;
		}
		set
		{
			_wrapper = value;
		}
	}

	public ITreeTableViewRendererFactory RendererFactory
	{
		get
		{
			return _rendererFactory;
		}
		set
		{
			_rendererFactory = value;
		}
	}

	public Guid RendererGuid
	{
		get
		{
			return _rendererGuid;
		}
		set
		{
			_rendererGuid = value;
		}
	}

	public object Tag
	{
		get
		{
			return _tag;
		}
		set
		{
			_tag = value;
		}
	}

	public PropertyType Type
	{
		get
		{
			return _type;
		}
		set
		{
			_type = value;
		}
	}

	public string UpperBound
	{
		get
		{
			return _upperBound;
		}
		set
		{
			_upperBound = value;
		}
	}

	public PropertyItem()
	{
		_stName = string.Empty;
		_stDescription = string.Empty;
		_category = string.Empty;
		_type = PropertyType.STRING;
		_access = PropertyAccess.WRITE_ACCESS;
		_lowerBound = string.Empty;
		_upperBound = string.Empty;
		_rendererGuid = Guid.Empty;
		_editorGuid = Guid.Empty;
	}

	public PropertyItem(string stName, string stDescription, object dataObject, string category, PropertyType type, PropertyAccess access, string lowerBound, string upperBound, Guid rendererGuid, ITreeTableViewRendererFactory rendererFactory, Guid editorGuid, ITreeTableViewEditorFactory editorFactory, object tag)
	{
		_stName = string.Empty;
		_stDescription = string.Empty;
		_category = string.Empty;
		_type = PropertyType.STRING;
		_access = PropertyAccess.WRITE_ACCESS;
		_lowerBound = string.Empty;
		_upperBound = string.Empty;
		_rendererGuid = Guid.Empty;
		_editorGuid = Guid.Empty;
		_stName = stName;
		_stDescription = stDescription;
		_dataObject = dataObject;
		_category = category;
		_type = type;
		_access = access;
		_lowerBound = lowerBound;
		_upperBound = upperBound;
		_rendererGuid = rendererGuid;
		_rendererFactory = rendererFactory;
		_editorGuid = editorGuid;
		_editorFactory = editorFactory;
		_tag = tag;
	}

	public object Clone()
	{
		PropertyItem obj = (PropertyItem)MemberwiseClone();
		obj.DataObject = ((DataObject is ICloneable) ? ((ICloneable)DataObject).Clone() : DataObject);
		return obj;
	}

	public bool Equals(PropertyItem item)
	{
		if ((DataObject == null || item.DataObject != null) && DataObject.Equals(item.DataObject) && Access == item.Access && !(RendererGuid != item.RendererGuid))
		{
			return !(EditorGuid != item.EditorGuid);
		}
		return false;
	}
}
