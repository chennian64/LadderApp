using System;
using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

public class CFCProjectCompareImplementationObjectProvider : ICFCImplementationObjectProvider
{
	private ICFCImplementationObject _implObj;

	public CFCProjectCompareImplementationObjectProvider(ICFCImplementationObject implObj)
	{
		_implObj = implObj;
	}

	public ICFCImplementationObject GetCFCImplementationObject(IObject obj)
	{
		if (_implObj != null)
		{
			return _implObj;
		}
		throw new ArgumentException("No implementation object defined.");
	}
}
