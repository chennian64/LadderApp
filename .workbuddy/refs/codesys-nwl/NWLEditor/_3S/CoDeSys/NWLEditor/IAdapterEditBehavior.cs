using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.NWLObject;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterEditBehavior
{
	int MainInput(IBoxTreeBox ibtb);

	int SmartDelete(IBoxTreeBox ibtb);

	void AppendOrSetTree(NWLCurrentSelection curSel, IBoxTree ibt);

	void ReplaceOrSetTree(NWLCurrentSelection curSel, int nIndex, IBoxTree ibt);

	IBoxTreeVisitor CreateTreeModificationProcessor(IModification2 modification, IBoxTree ibtToSkip);

	IBoxTreeVisitor CreateSafetySetter(ISignature signature, IPreCompileContext precom, INetwork inw, int i);

	void AcceptModificationProcessor(IBoxTree ibt, IBoxTreeVisitor processor);

	void InsertExecuteBox();

	void RepairImplementation();
}
