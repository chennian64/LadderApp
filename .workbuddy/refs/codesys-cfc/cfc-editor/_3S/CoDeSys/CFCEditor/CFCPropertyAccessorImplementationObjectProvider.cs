using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.PropertyObject;

namespace _3S.CoDeSys.CFCEditor;

internal class CFCPropertyAccessorImplementationObjectProvider : ICFCImplementationObjectProvider
{
	public ICFCImplementationObject GetCFCImplementationObject(IObject obj)
	{
		IPropertyAccessorObject val = (IPropertyAccessorObject)(object)((obj is IPropertyAccessorObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (ICFCImplementationObject)(object)((implementation is ICFCImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type.");
	}
}
