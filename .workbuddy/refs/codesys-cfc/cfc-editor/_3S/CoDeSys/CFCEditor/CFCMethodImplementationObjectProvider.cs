using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.MethodObject;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCMethodImplementationObjectProvider : ICFCImplementationObjectProvider
{
	public ICFCImplementationObject GetCFCImplementationObject(IObject obj)
	{
		IPOUMethodObject val = (IPOUMethodObject)(object)((obj is IPOUMethodObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (ICFCImplementationObject)(object)((implementation is ICFCImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
