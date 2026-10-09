using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLTransitionImplementationObjectProvider : INWLImplementationObjectProvider
{
	public INWLImplementationObject GetNWLImplementationObject(IObject obj)
	{
		ITransitionObject val = (ITransitionObject)(object)((obj is ITransitionObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (INWLImplementationObject)(object)((implementation is INWLImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
