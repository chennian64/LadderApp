using System.Collections.Generic;
using System.Text;
using _3S.CoDeSys.Core;
using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.Core.LanguageModel;
using _3S.CoDeSys.Core.Messages;
using _3S.CoDeSys.Core.Objects;

namespace _3S.CoDeSys.AlarmConfigurationObjects;

[TypeGuid("{747C23BA-4267-4407-BBE0-2E3D0C150C3C}")]
[StorageVersion("3.4.3.0")]
internal sealed class EventObservation : GenericObject2, IEventObservation, IObservationType, IConfigurable, ISupportSimpleCsvExport, ISupportSimpleCsvImport
{
	public string Name => Strings.EventObservation_Name;

	public string Details => string.Empty;

	public ObservationType Type => (ObservationType)6;

	public IObservationType NewInstance => (IObservationType)(object)new EventObservation();

	public string AlarmCondition => null;

	public Operator[] SupportedOperators => null;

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

	public string GetCsvSnippet(string stDelimiter, int iCountColumns)
	{
		StringBuilder stringBuilder = new StringBuilder();
		for (int i = 1; i < iCountColumns; i++)
		{
			stringBuilder.Append(stDelimiter);
		}
		return stringBuilder.ToString();
	}

	public ICollection<IMessage> FillFromCsv(string[] stCsvData, int iRow, int iColumn)
	{
		List<IMessage> list = new List<IMessage>();
		for (int i = 0; i < stCsvData.Length; i++)
		{
			if (!string.IsNullOrEmpty(stCsvData[i]))
			{
				list.Add((IMessage)(object)new AlarmImportMessage(string.Format(Strings.ImportUnusedToken_Error, stCsvData[i]), (Severity)4, iRow, iColumn, i));
			}
		}
		if (list.Count == 0)
		{
			return null;
		}
		return list;
	}
}
