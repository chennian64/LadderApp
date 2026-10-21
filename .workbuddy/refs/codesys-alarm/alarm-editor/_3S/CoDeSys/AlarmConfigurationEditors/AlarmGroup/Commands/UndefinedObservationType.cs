using _3S.CoDeSys.AlarmConfigurationObjects;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

internal sealed class UndefinedObservationType : IObservationType, IConfigurable
{
	private string _stUnknownObservationType;

	public ObservationType Type => (ObservationType)(-1);

	public IObservationType NewInstance => (IObservationType)(object)new UndefinedObservationType();

	public string Name => _stUnknownObservationType;

	public string Details => string.Empty;

	internal UndefinedObservationType()
	{
	}

	internal UndefinedObservationType(string stUnknownObservationType)
	{
		_stUnknownObservationType = stUnknownObservationType;
	}

	public SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition)
	{
		return null;
	}

	public string GetContentString(EditorPosition position)
	{
		return string.Empty;
	}

	public IMessage Replace(long nPosition, EditorPosition position, short nPositionOffset, int nLength, string stReplacement, IMetaObject moAlarmGroup)
	{
		return null;
	}
}
