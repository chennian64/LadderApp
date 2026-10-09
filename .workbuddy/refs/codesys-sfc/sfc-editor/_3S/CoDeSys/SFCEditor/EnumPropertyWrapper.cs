using System;
using System.Collections;
using _3S.CoDeSys.PropertyView;

namespace _3S.CoDeSys.SFCEditor;

public class EnumPropertyWrapper : IPropertyViewObjectWrapper
{
	private ArrayList _objectList;

	private int _nSelection;

	public ArrayList ArrayListObject
	{
		get
		{
			return _objectList;
		}
		set
		{
			_objectList = value;
		}
	}

	public object StandardObject
	{
		get
		{
			return _nSelection;
		}
		set
		{
			if (value.GetType() == typeof(string))
			{
				for (int i = 0; i < _objectList.Count; i++)
				{
					if (_objectList[i].ToString().Equals(value.ToString()))
					{
						_nSelection = i;
					}
				}
			}
			else
			{
				if (!_nSelection.GetType().IsAssignableFrom(value.GetType()))
				{
					throw new InvalidOperationException("Enum contents has to be of type 'string' or 'int'");
				}
				_nSelection = (int)value;
			}
		}
	}

	public EnumPropertyWrapper(string[] stlEnumValues)
	{
		_objectList = new ArrayList();
		for (int i = 0; i < stlEnumValues.Length; i++)
		{
			_objectList.Add(stlEnumValues[i]);
		}
		_nSelection = 0;
	}

	public object ConvertToStandardObject(ArrayList arrayObject)
	{
		object obj = arrayObject[0];
		if (obj.GetType() == typeof(string))
		{
			for (int i = 0; i < _objectList.Count; i++)
			{
				if (_objectList[i].ToString().Equals(obj.ToString()))
				{
					return i;
				}
			}
			return 0;
		}
		throw new InvalidOperationException("Enum contents has to be of type 'string'");
	}

	public ArrayList ConvertToArrayObject(object standardObject)
	{
		return _objectList;
	}
}
