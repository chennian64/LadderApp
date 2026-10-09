using System;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.SFCObject;

[TypeGuid("{7F9293F3-E1F9-462c-B343-66A1802EED88}")]
public class SFCImplementationObjectComparer : IEmbeddedObjectComparer
{
	public bool AcceptsObjectType(Type embeddedObjectType)
	{
		if (embeddedObjectType != null)
		{
			return typeof(ISFCImplementationObject).IsAssignableFrom(embeddedObjectType);
		}
		return false;
	}

	public bool CheckEquality(IEmbeddedObject leftEmbeddedObject, IEmbeddedObject rightEmbeddedObject, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		//IL_0001: Unknown result type (might be due to invalid IL or missing references)
		//IL_0007: Expected O, but got Unknown
		//IL_0008: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Expected O, but got Unknown
		ISFCImplementationObject val = (ISFCImplementationObject)leftEmbeddedObject;
		ISFCImplementationObject val2 = (ISFCImplementationObject)rightEmbeddedObject;
		if (val == null && val2 == null)
		{
			return true;
		}
		if ((val == null && val2 != null) || (val != null && val2 == null))
		{
			return false;
		}
		return ((IDiffComparer)new SFCElementsComparer()).Equals((object)val.Root, (object)val2.Root, bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties);
	}
}
