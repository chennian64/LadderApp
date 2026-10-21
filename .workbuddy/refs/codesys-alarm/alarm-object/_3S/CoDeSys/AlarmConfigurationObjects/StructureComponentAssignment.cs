using System;
using System.Collections.Generic;
using System.Text;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{38C7A059-8D24-4913-ADDD-2907D6EFBE6F}")]
[StorageVersion("3.4.3.0")]
internal sealed class StructureComponentAssignment : GenericObject2, IStructureComponentAssignment, ICloneable
{
	[DefaultSerialization("LValue")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stLValue;

	[DefaultSerialization("RValue")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stRValue;

	[DefaultSerialization("Type")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private TypeClass _type;

	[DefaultSerialization("Mandatory")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private bool _bMandatory;

	public string LValue
	{
		get
		{
			return _stLValue;
		}
		set
		{
			_stLValue = value;
		}
	}

	public string RValue
	{
		get
		{
			return _stRValue;
		}
		set
		{
			_stRValue = value;
		}
	}

	public TypeClass Type
	{
		get
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			return _type;
		}
		set
		{
			//IL_0001: Unknown result type (might be due to invalid IL or missing references)
			//IL_0002: Unknown result type (might be due to invalid IL or missing references)
			_type = value;
		}
	}

	public bool Mandatory
	{
		get
		{
			return _bMandatory;
		}
		set
		{
			_bMandatory = value;
		}
	}

	public SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition)
	{
		//IL_001a: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stRValue))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stRValue, tablePosition);
		}
		return list.ToArray();
	}

	public override object Clone()
	{
		//IL_001f: Unknown result type (might be due to invalid IL or missing references)
		//IL_0024: Unknown result type (might be due to invalid IL or missing references)
		return new StructureComponentAssignment
		{
			_stLValue = _stLValue,
			_stRValue = _stRValue,
			_type = _type,
			_bMandatory = _bMandatory
		};
	}

	public override string ToString()
	{
		//IL_0060: Unknown result type (might be due to invalid IL or missing references)
		StringBuilder stringBuilder = new StringBuilder();
		if (string.IsNullOrEmpty(_stLValue))
		{
			stringBuilder.Append("?");
		}
		else
		{
			stringBuilder.Append(_stLValue);
		}
		stringBuilder.Append(" := ");
		if (!string.IsNullOrEmpty(_stRValue))
		{
			stringBuilder.Append(_stRValue);
		}
		stringBuilder.Append(" (").Append(_type);
		if (_bMandatory)
		{
			stringBuilder.Append(", Mandatory");
		}
		stringBuilder.Append(")");
		return stringBuilder.ToString();
	}
}
