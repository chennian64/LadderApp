using System;
using _3S.CoDeSys.Core.Objects;
using _3S.CoDeSys.ImplementationObject;
using _3S.CoDeSys.NWLObject;
using _3S.CoDeSys.PropertyObject;

namespace _3S.CoDeSys.NWLEditor;

internal class NWLAccessorImplementationObjectProvider : INWLImplementationObjectProvider
{
	public INWLImplementationObject GetNWLImplementationObject(IObject obj)
	{
		IPropertyAccessorObject val = (IPropertyAccessorObject)(object)((obj is IPropertyAccessorObject) ? obj : null);
		if (val != null)
		{
			IImplementationObject implementation = val.Implementation;
			return (INWLImplementationObject)(object)((implementation is INWLImplementationObject) ? implementation : null);
		}
		throw new ArgumentException("Wrong type");
	}
}
