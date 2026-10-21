namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

internal sealed class MessageSpecification
{
	private int _iWhichMessage;

	private string _stLanguage;

	internal int WhichMessage => _iWhichMessage;

	internal string Language => _stLanguage;

	internal MessageSpecification(int iWhichMessage, string stLanguage)
	{
		_iWhichMessage = iWhichMessage;
		_stLanguage = stLanguage;
	}

	public override string ToString()
	{
		return $"{_iWhichMessage}_{_stLanguage}";
	}
}
