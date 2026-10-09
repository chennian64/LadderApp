using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.NWLEditor;

public interface IAdapterInputAssistant
{
	bool InputAssistantEnableWithNamespace { get; }

	bool InputAssistantAddPOUsCategory { get; }

	Operator[] InputAssistantTypes { get; }

	bool InputAssistantShowAddressColumn { get; }

	IFBDImplementationKeywordsInputAssistantCategory InputAssistantKeywordsCategory { get; }

	IConversionOperatorsInputAssistantCategory InputAssistantConversionOperatorsCategory { get; }

	bool InputAssistantSeparateLocalAndGlobalVars { get; }

	AcceptSignatureEventHandler InputAssistantCallbackSignatureOnlyLocal { get; }

	AcceptVariableEventHandler InputAssistantCallbackVariableOnlyLocal { get; }

	AcceptSignatureEventHandler InputAssistantCallbackSignatureOnlyGlobal { get; }

	bool InputAssistantUseKeywordsInVariables { get; }
}
