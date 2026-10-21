using System;
using _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.ExportColumns;

namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands;

internal sealed class ExportColumnFactory
{
	private static ExportColumnFactory s_Instance;

	internal static ExportColumnFactory Instance
	{
		get
		{
			if (s_Instance == null)
			{
				s_Instance = new ExportColumnFactory();
			}
			return s_Instance;
		}
	}

	private ExportColumnFactory()
	{
	}

	internal IExportColumn CreateInstance(EExportColumns eExportColumn)
	{
		return new SimpleExportColumn(eExportColumn);
	}

	internal IExportColumn CreateInstance(int iWhichMessage, string stLanguage)
	{
		return new MessageExportColumn(iWhichMessage, stLanguage);
	}

	internal IExportColumn CreateInstance(int iIndexOfDetailColumn)
	{
		return new DetailsSectionExportColumn(iIndexOfDetailColumn);
	}

	internal IExportColumn CreateInstance(string stHeaderToken, int iCountColumnsDetailSection)
	{
		IExportColumn exportColumn = null;
		try
		{
			EExportColumns eExportColumns = (EExportColumns)Enum.Parse(typeof(EExportColumns), stHeaderToken);
			if (EExportColumns.Message == eExportColumns)
			{
				exportColumn = new MessageExportColumn(1, "");
			}
			else
			{
				exportColumn = new SimpleExportColumn(eExportColumns);
				if (EExportColumns.Message2 <= eExportColumns && eExportColumns <= EExportColumns.Message10)
				{
					exportColumn = new MessageExportColumn((int)(2 + eExportColumns - 19), "");
				}
			}
		}
		catch (ArgumentException)
		{
		}
		if (exportColumn == null)
		{
			string text = EExportColumns.Details.ToString();
			string text2 = EExportColumns.Message.ToString();
			if (stHeaderToken.StartsWith(text))
			{
				string s = stHeaderToken.Substring(text.Length);
				int result = 0;
				if (int.TryParse(s, out result) && 1 <= result && result <= iCountColumnsDetailSection)
				{
					exportColumn = new DetailsSectionExportColumn(result);
				}
			}
			else if (stHeaderToken.StartsWith(text2))
			{
				string text3 = stHeaderToken.Substring(text2.Length);
				int result2 = -1;
				if (string.Empty.Equals(text3))
				{
					exportColumn = new MessageExportColumn(1, "");
				}
				else if (int.TryParse(text3, out result2))
				{
					exportColumn = new MessageExportColumn(result2, "");
				}
				else if (text3.StartsWith("_"))
				{
					string stLanguage = text3.Substring(1);
					exportColumn = new MessageExportColumn(1, stLanguage);
				}
				else
				{
					string[] array = text3.Split('_');
					if (array != null && 2 == array.Length && int.TryParse(array[0], out result2))
					{
						exportColumn = new MessageExportColumn(result2, array[1]);
					}
				}
			}
		}
		if (exportColumn == null)
		{
			exportColumn = new UndefinedExportColumn(stHeaderToken);
		}
		return exportColumn;
	}
}
