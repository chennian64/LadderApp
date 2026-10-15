using System;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ProjectCompare;

namespace _3S.CoDeSys.CFCObject;

[TypeGuid("{D64F00C5-CE7B-422B-ABCB-26B7A88514AA}")]
public class CFCImplementationObjectComparer : IEmbeddedObjectComparer
{
	public bool AcceptsObjectType(Type embeddedObjectType)
	{
		if (embeddedObjectType != null)
		{
			return typeof(ICFCImplementationObject).IsAssignableFrom(embeddedObjectType);
		}
		return false;
	}

	public bool CheckEquality(IEmbeddedObject leftEmbeddedObject, IEmbeddedObject rightEmbeddedObject, bool bIgnoreWhitespace, bool bIgnoreComments, bool bIgnoreProperties)
	{
		ICFCImplementationObject val = (ICFCImplementationObject)(object)((leftEmbeddedObject is ICFCImplementationObject) ? leftEmbeddedObject : null);
		ICFCImplementationObject val2 = (ICFCImplementationObject)(object)((rightEmbeddedObject is ICFCImplementationObject) ? rightEmbeddedObject : null);
		if (val == null && val2 == null)
		{
			return true;
		}
		if ((val == null && val2 != null) || (val != null && val2 == null))
		{
			return false;
		}
		ICFCItemList items = val.Items;
		ICFCItemList items2 = val2.Items;
		if (items.Count != items2.Count)
		{
			return false;
		}
		CFCItemComparer cFCItemComparer = new CFCItemComparer();
		cFCItemComparer.Initialize(val, val2);
		for (int i = 0; i < items.Count; i++)
		{
			if (!cFCItemComparer.Equals(items[i], items2[i], bIgnoreWhitespace, bIgnoreComments, bIgnoreProperties))
			{
				return false;
			}
		}
		return true;
	}
}
