using System;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

internal sealed class MessageColumnOrderCheck
{
	private int _iWhichMessage;

	private int _iDefaultLanguagePosition;

	private int _iMinimumLanguagePosition;

	internal bool IsValid => _iDefaultLanguagePosition < _iMinimumLanguagePosition;

	internal int WhichMessage => _iWhichMessage;

	internal int DefaultLanguagePosition => _iDefaultLanguagePosition;

	internal MessageColumnOrderCheck(int iWhichMessage)
	{
		_iWhichMessage = iWhichMessage;
		_iMinimumLanguagePosition = int.MaxValue;
	}

	internal void SetDefaultLanguagePosition(int iPosition)
	{
		_iDefaultLanguagePosition = iPosition;
	}

	internal void SetLanguagePosition(int iPosition)
	{
		_iMinimumLanguagePosition = Math.Min(_iMinimumLanguagePosition, iPosition);
	}
}
