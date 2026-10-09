using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterVanguard
{
	bool IsIBoxTreeBox8(IBoxTreeBox ibtb);

	bool ContainsExtensibleInputs(IBoxTreeBox ibtb);

	void SetContainsExtensibleInputs(IBoxTreeBox ibtb, bool bValue);

	bool ProvidesSTSnippet(IBoxTreeBox ibtb);

	void SetProvidesSTSnippet(IBoxTreeBox ibtb, bool bValue);

	bool IsIFlags3(IFlags flags);

	bool FlagExtensible(IFlags flags);

	void SetFlagExtensible(IFlags flags, bool bValue);
}
