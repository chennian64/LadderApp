using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.POUObject;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPOUImplementationObjectProvider : ICFCImplementationObjectProvider
{
	public ICFCImplementationObject GetCFCImplementationObject(IObject obj)
	{
		IPOUObject val = (IPOUObject)(object)((obj is IPOUObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (ICFCImplementationObject)(object)((implementation is ICFCImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
