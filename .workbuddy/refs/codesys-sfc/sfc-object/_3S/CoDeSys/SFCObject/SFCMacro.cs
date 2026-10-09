using System;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{AB40CF8E-1FE8-43b9-AAC3-2242E32C7F9E}")]
[StorageVersion("3.3.0.0")]
public class SFCMacro : SFCElement, ISFCMacro, ISFCSegmentElement, ISFCElement, ISFCItem, IGenericObject, IArchivable, ICloneable, IComparable, ISFCAttributeContainer
{
	[DefaultSerialization("Segment")]
	[StorageVersion("3.3.0.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected SFCSegment _segment = new SFCSegment();

	public override long Id
	{
		get
		{
			return base.Id;
		}
		set
		{
			base.Id = value;
			_segment.IdParent = Id;
		}
	}

	public ISFCSegment GetSegment()
	{
		return (ISFCSegment)(object)_segment;
	}

	public override void Accept(ISFCElementVisitor sfcvisitor)
	{
		sfcvisitor.VisitMacro((ISFCMacro)(object)this);
	}
}
