using System;
using System.Collections.Generic;
using System.Text;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{084D18AD-0BBB-4941-AC36-893CB95A791E}")]
[StorageVersion("3.4.3.0")]
internal sealed class ExecuteNotifiable : AbstractNotifiable, IExecuteNotifiable, IAlarmNotifiable, IConfigurable, IAlarmNotifiable2
{
	[DefaultSerialization("Executable")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string _stExecutable;

	[DefaultSerialization("Parameters")]
	[StorageVersion("3.4.3.0")]
	[DefaultDuplication(/*Could not decode attribute arguments.*/)]
	private string[] _stParameters;

	public string Name => Strings.ExecuteNotifiable_Name;

	public string Details
	{
		get
		{
			//IL_000e: Unknown result type (might be due to invalid IL or missing references)
			if (string.IsNullOrEmpty(_stExecutable))
			{
				throw new IncompleteConfigurationException((object)this);
			}
			StringBuilder stringBuilder = new StringBuilder();
			stringBuilder.Append(_stExecutable);
			if (_stParameters != null && _stParameters.Length != 0)
			{
				for (int i = 0; i < _stParameters.Length; i++)
				{
					stringBuilder.Append(" ").Append(_stParameters[i]);
				}
			}
			return stringBuilder.ToString();
		}
	}

	public string Executable
	{
		get
		{
			return _stExecutable;
		}
		set
		{
			_stExecutable = value;
		}
	}

	public string[] Parameters
	{
		get
		{
			return _stParameters;
		}
		set
		{
			_stParameters = value;
		}
	}

	public IAlarmNotifiable NewInstance => (IAlarmNotifiable)(object)new ExecuteNotifiable();

	public SearchableTextBlock[] GetSearchableTextBlocks(EditorPosition tablePosition, int iIndex)
	{
		//IL_001c: Unknown result type (might be due to invalid IL or missing references)
		//IL_0048: Unknown result type (might be due to invalid IL or missing references)
		List<SearchableTextBlock> list = new List<SearchableTextBlock>();
		if (!string.IsNullOrEmpty(_stExecutable))
		{
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, _stExecutable, (EditorPosition)6, tablePosition);
		}
		if (_stParameters != null && _stParameters.Length != 0)
		{
			string stText = string.Join(" ", _stParameters);
			AlarmConfigurationChildObject.AddSearchableTextBlock(list, stText, (EditorPosition)7, tablePosition);
		}
		return list.ToArray();
	}

	public string GetContentString(EditorPosition position)
	{
		//IL_0006: Unknown result type (might be due to invalid IL or missing references)
		//IL_0009: Invalid comparison between Unknown and I8
		//IL_000b: Unknown result type (might be due to invalid IL or missing references)
		//IL_000e: Invalid comparison between Unknown and I8
		string result = string.Empty;
		if ((long)position != 6)
		{
			if ((long)position == 7)
			{
				result = string.Join(" ", _stParameters);
			}
		}
		else
		{
			result = _stExecutable;
		}
		return result;
	}

	public IMessage Replace(EditorPosition position, short nPositionOffset, int nLength, string stReplacement)
	{
		//IL_0000: Unknown result type (might be due to invalid IL or missing references)
		//IL_0003: Invalid comparison between Unknown and I8
		//IL_0005: Unknown result type (might be due to invalid IL or missing references)
		//IL_0008: Invalid comparison between Unknown and I8
		if ((long)position != 6)
		{
			if ((long)position == 7)
			{
				string stString = string.Join(" ", _stParameters);
				AlarmCommon.Replace(ref stString, nPositionOffset, nLength, stReplacement);
				_stParameters = stString.Split(' ');
			}
		}
		else
		{
			AlarmCommon.Replace(ref _stExecutable, nPositionOffset, nLength, stReplacement);
		}
		return null;
	}

	public bool IsSupportedExpression(IExpression expression)
	{
		return true;
	}

	public bool DeriveConfiguration(string stDetail)
	{
		_stParameters = null;
		if (string.IsNullOrEmpty(stDetail))
		{
			_stExecutable = string.Empty;
		}
		else
		{
			string[] array = stDetail.Split(new char[1] { ' ' }, StringSplitOptions.RemoveEmptyEntries);
			_stExecutable = array[0];
			if (1 < array.Length)
			{
				_stParameters = new string[array.Length - 1];
				for (int i = 1; i < array.Length; i++)
				{
					_stParameters[i - 1] = array[i];
				}
			}
		}
		return true;
	}
}
