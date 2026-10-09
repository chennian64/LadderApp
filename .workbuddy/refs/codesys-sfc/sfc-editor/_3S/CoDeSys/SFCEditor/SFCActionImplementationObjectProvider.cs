using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.SFCObject;

namespace _3S.CoDeSys.SFCEditor;

internal class SFCActionImplementationObjectProvider : ISFCImplementationObjectProvider
{
	public ISFCImplementationObject GetSFCImplementationObject(IObject obj)
	{
		IActionObject val = (IActionObject)(object)((obj is IActionObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (ISFCImplementationObject)(object)((implementation is ISFCImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
