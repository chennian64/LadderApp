using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.POUObject;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLPOUImplementationObjectProvider : INWLImplementationObjectProvider
{
	public INWLImplementationObject GetNWLImplementationObject(IObject obj)
	{
		IPOUObject val = (IPOUObject)(object)((obj is IPOUObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			INWLImplementationObject val2 = (INWLImplementationObject)(object)((implementation is INWLImplementationObject) ? implementation : null);
			if (val2 != null)
			{
				return val2;
			}
		}
		throw new ArgumentException("Wrong type.");
	}
}
