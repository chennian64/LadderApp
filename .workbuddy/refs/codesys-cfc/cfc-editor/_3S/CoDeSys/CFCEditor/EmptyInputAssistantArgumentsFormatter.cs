using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.CFCEditor;

internal class EmptyInputAssistantArgumentsFormatter : IInputAssistantArgumentsFormatter
{
	internal static readonly IInputAssistantArgumentsFormatter SINGLETON = (IInputAssistantArgumentsFormatter)(object)new EmptyInputAssistantArgumentsFormatter();

	public string FormatString(ISignature signature)
	{
		return string.Empty;
	}
}
