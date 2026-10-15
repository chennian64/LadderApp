using _3S.CoDeSys.CFCObject;
using _3S.CoDeSys.Core.Components;

namespace _3S.CoDeSys.CFCEditor;

public class CFCCompareWrapper
{
	public ICFCImplementationObjectProvider OriginalImplementationObjectProvider { get; set; }

	public CFCProjectCompareImplementationObjectProvider ImplementationObjectProvider => new CFCProjectCompareImplementationObjectProvider(ImplementationObject);

	public ICFCImplementationObject ImplementationObject { get; set; }

	public bool PageOriented
	{
		get
		{
			if (ImplementationObject != null)
			{
				if (!(TypeGuidAttribute.FromObject((object)ImplementationObject).Guid == Common.GUID_PAGEORIENTED_CFCIMPLEMENTATIONOBJECT))
				{
					return false;
				}
				return true;
			}
			return false;
		}
	}
}
