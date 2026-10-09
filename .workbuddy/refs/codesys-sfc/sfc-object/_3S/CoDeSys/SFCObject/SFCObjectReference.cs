using System;

namespace _3S.CoDeSys.SFCObject;

internal class SFCObjectReference : ISFCObjectReference
{
	public string Name { get; set; }

	public Guid ObjectGuid { get; set; }

	public Guid OwnerObjectGuid { get; set; }

	public SFCReferencedObjectType RefType { get; set; }

	public ISFCAttribute Attribute { get; set; }

	public ISFCTransition Transition { get; set; }

	public ISFCStep Step { get; set; }

	public bool Embedded { get; set; }
}
