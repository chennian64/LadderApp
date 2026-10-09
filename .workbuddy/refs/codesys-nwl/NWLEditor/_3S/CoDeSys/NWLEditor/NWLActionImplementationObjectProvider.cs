using System;
using _3S.CoDeSys.ActionObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLActionImplementationObjectProvider : INWLImplementationObjectProvider
{
	public INWLImplementationObject GetNWLImplementationObject(IObject obj)
	{
		IActionObject val = (IActionObject)(object)((obj is IActionObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (INWLImplementationObject)(object)((implementation is INWLImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
