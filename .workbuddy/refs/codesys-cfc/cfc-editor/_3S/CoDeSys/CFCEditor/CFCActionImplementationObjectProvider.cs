using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCActionImplementationObjectProvider : ICFCImplementationObjectProvider
{
	public ICFCImplementationObject GetCFCImplementationObject(IObject obj)
	{
		IActionObject val = (IActionObject)(object)((obj is IActionObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (ICFCImplementationObject)(object)((implementation is ICFCImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
