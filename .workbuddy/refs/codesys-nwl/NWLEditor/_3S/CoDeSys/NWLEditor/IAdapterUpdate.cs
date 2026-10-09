using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterUpdate
{
	void SaveObjectCopy(INWLImplementationObject implObj);

	void TriggerUpdate(INWLImplementationObject implObj);

	void AppendNetworkWithoutUpdate(INWLImplementationObject implObj, INetwork inw);

	void InsertNetworkWithoutUpdate(INWLImplementationObject implObj, int nIndex, INetwork inw);

	void RemoveNetworkWithoutUpdate(INWLImplementationObject implObj, int nIndex);

	void InvalidateFBD(INetworkWithIL inwil);

	void InvalidateIL(INetworkWithIL inwil);

	void SaveItself(bool bCommit);

	bool PresentationConsistencyCheck(INWLImplementationObject implObj);
}
