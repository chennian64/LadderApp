using _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration.NotificationActions;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

internal abstract class AbstractNotifiable : GenericObject2, IUpdateableGuids
{
	[DefaultSerialization("LanguageModelData")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	protected AbstractNotifableLanguageModelData _abstractNotifableLanguageModelData = new AbstractNotifableLanguageModelData();

	internal AbstractNotifableLanguageModelData LanguageModelData => _abstractNotifableLanguageModelData;

	public void UpdateGuids()
	{
		_abstractNotifableLanguageModelData = new AbstractNotifableLanguageModelData();
	}
}
