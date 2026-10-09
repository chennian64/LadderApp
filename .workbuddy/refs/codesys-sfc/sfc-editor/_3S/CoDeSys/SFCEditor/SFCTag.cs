using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.InputAssistant;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

[TypeGuid("{4108C974-2073-48be-9DD3-30E29D3C2B21}")]
[StorageVersion("3.4.3.0")]
public class SFCTag : GenericObject2, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	private Guid _guid;

	private ISFCElement _sfcElement;

	private SFCTagType _tagType;

	private int _nIndex;

	public SFCTagType TagType => _tagType;

	public Guid Guid => _guid;

	public int Index
	{
		get
		{
			return _nIndex;
		}
		set
		{
			_nIndex = value;
		}
	}

	public ISFCAttribute Name => null;

	public ISFCAttribute Comment => null;

	public ISFCAttribute Exclude => null;

	public ISFCAttribute Symbol => null;

	public string VariableName => null;

	public long Id => -1L;

	public long IdParent => -1L;

	public long IDVOID => -1L;

	public ISFCElement Element
	{
		get
		{
			return _sfcElement;
		}
		set
		{
			_sfcElement = value;
		}
	}

	public IInputAssistantCategory[] InputAssistantCategories => null;

	public ISFCAttribute[] Attributes => null;

	public event SFCItemIdChangedEventHandler IdChanged
	{
		add
		{
		}
		remove
		{
		}
	}

	public event SFCAttributeEventHandler AttributeAdded
	{
		add
		{
		}
		remove
		{
		}
	}

	public SFCTag()
	{
	}

	public SFCTag(SFCTagType tagType, Guid guid, ISFCElement sfcElement)
	{
		_tagType = tagType;
		_guid = guid;
		_sfcElement = sfcElement;
	}

	public void Accept(ISFCElementVisitor sfcvisitor)
	{
	}

	public string GetVariableType(string stNamespace)
	{
		return null;
	}

	public string GetContentString(ref short nOffset, ref int nLength, bool bWord)
	{
		return null;
	}

	public ISFCAttribute GetAttribute(Guid attribute)
	{
		return null;
	}
}
