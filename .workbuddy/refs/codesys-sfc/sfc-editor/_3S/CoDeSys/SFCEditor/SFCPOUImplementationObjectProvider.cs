using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.POUObject;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCPOUImplementationObjectProvider : ISFCImplementationObjectProvider
{
	public ISFCImplementationObject GetSFCImplementationObject(IObject obj)
	{
		IPOUObject val = (IPOUObject)(object)((obj is IPOUObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			ISFCImplementationObject val2 = (ISFCImplementationObject)(object)((implementation is ISFCImplementationObject) ? implementation : null);
			if (val2 != null)
			{
				return val2;
			}
		}
		throw new ArgumentException("Wrong type.");
	}
}
