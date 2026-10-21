namespace _3S.CoDeSys.AlarmConfigurationObjects.CodeGeneration;

internal abstract class OriginalDataSourceTypeGenerator
{
	protected string OriginalDataSourceTypeAttribute
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}' := 'original'}}", "OriginalDataSourceType");
			}
			return result;
		}
	}

	protected string DataSourceHiddenItemAttribute
	{
		get
		{
			string result = string.Empty;
			if (CompilerVersions.GE_V35_1)
			{
				result = string.Format("{{attribute '{0}'}}", "DataSourceHiddenItem");
			}
			return result;
		}
	}
}
