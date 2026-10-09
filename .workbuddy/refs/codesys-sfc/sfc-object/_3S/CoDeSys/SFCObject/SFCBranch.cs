using System;
using _3S.CoDeSys.CommonUtility.GenericValue;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{E221B778-BB8F-44ba-8A6A-F796287D4E62}")]
[StorageVersion("3.3.0.0")]
public class SFCBranch : SFCContainer, ISFCBranch, ISFCSegmentElement, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer, ISFCContainer
{
	public bool Parallel
	{
		get
		{
			IGenericValue value = GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_PARALLEL).Value;
			return ((IBoolValue)(((value is IBoolValue) ? value : null) ?? throw new InvalidOperationException("Attribute Parallel is not of type BOOL"))).TypedValue;
		}
		set
		{
			IGenericValue value2 = GetMandatoryAttribute(SFCAttributeFactory.GUID_ATTRIBUTE_PARALLEL).Value;
			((IBoolValue)(((value2 is IBoolValue) ? value2 : null) ?? throw new InvalidOperationException("Attribute Parallel is not of type BOOL"))).TypedValue = value;
		}
	}

	public int SegmentCount => base.Count;

	public ISFCSegment GetSegment(int idx)
	{
		ISFCElement obj = Get(idx);
		return (ISFCSegment)(object)((obj is ISFCSegment) ? obj : null);
	}

	public void InsertSegment(int idx, ISFCSegment segment)
	{
		Insert(idx, (ISFCElement)(object)segment);
	}

	public void AppendSegment(ISFCSegment segment)
	{
		Append((ISFCElement)(object)segment);
	}

	public void RemoveSegment(int idx)
	{
		Remove(idx);
	}

	public override void Accept(ISFCElementVisitor sfcvisitor)
	{
		sfcvisitor.VisitBranch((ISFCBranch)(object)this);
	}
}
