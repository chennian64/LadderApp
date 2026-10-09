using System.Collections.Generic;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class RefGuidComparer : IEqualityComparer<ISFCObjectReference>
{
	public bool Equals(ISFCObjectReference x, ISFCObjectReference y)
	{
		return x.ObjectGuid.Equals(y.ObjectGuid);
	}

	public int GetHashCode(ISFCObjectReference obj)
	{
		return obj.ObjectGuid.GetHashCode();
	}
}
