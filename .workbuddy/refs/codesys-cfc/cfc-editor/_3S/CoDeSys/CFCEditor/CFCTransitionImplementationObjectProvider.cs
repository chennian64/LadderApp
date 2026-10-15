using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.TransitionObject;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCTransitionImplementationObjectProvider : ICFCImplementationObjectProvider
{
	public ICFCImplementationObject GetCFCImplementationObject(IObject obj)
	{
		ITransitionObject val = (ITransitionObject)(object)((obj is ITransitionObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (ICFCImplementationObject)(object)((implementation is ICFCImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
