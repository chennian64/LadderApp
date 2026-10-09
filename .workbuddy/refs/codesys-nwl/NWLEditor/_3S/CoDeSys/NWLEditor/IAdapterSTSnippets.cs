using _3S.CoDeSys.OnlineUI;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterSTSnippets
{
	void ApplyOnlineStateForSTSnippets(OnlineState onlineState, bool bVisible);

	bool GetSelectionInSTSnippets(out long nPosition, out int nLength);

	void SelectInSTSnippets(long nPosition, int nLength);

	void RegisterSTControl(object cell);

	void UnregisterSTControl(object cell);

	void ReplaceInSTSnippets(long nId, long nPosition, int nLength, string stReplacement);
}
