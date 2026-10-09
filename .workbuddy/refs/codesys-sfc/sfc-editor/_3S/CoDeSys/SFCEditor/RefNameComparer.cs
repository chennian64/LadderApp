using System.Collections.Generic;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class RefNameComparer : IEqualityComparer<ISFCObjectReference>
{
	public bool Equals(ISFCObjectReference x, ISFCObjectReference y)
	{
		return x.Name.Equals(y.Name);
	}

	public int GetHashCode(ISFCObjectReference obj)
	{
		return obj.Name.GetHashCode();
	}
}
