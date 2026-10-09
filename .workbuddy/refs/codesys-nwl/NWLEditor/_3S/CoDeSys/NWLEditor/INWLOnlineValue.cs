using _3S.CoDeSys.Core.LanguageModel;

namespace _3S.CoDeSys.NWLEditor;

public interface INWLOnlineValue
{
	uint? Value { get; }

	bool Valid { get; }

	IVarRef VarRef { get; }

	NWLOnlineValueType Type { get; }

	INWLOnlineValue WiredOr { get; set; }

	FlowControlState FlowState { get; set; }
}
