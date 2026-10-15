using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.CFCEditor;

public interface ICFCImplementationObjectProvider
{
	ICFCImplementationObject GetCFCImplementationObject(IObject obj);
}
