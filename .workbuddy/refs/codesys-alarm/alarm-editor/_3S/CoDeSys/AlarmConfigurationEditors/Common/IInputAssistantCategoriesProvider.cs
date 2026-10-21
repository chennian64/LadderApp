using _3S.CoDeSys.InputAssistant;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Common;

internal interface IInputAssistantCategoriesProvider
{
	IInputAssistantCategory[] GetCategories(object distingguishingObject);
}
