namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterVisibility
{
	bool AllowUpdate(bool bViewOpened);

	void VisibilityChanged(bool bVisible);
}
