namespace _3S.CoDeSys.AlarmConfigurationObjects.AlarmConfiguration.SyncDownload;

internal sealed class AlarmConfigurationDescriptionFile
{
	private string _stXmlContent;

	private string _stFileName;

	internal string XmlContent => _stXmlContent;

	internal string FileName => _stFileName;

	internal AlarmConfigurationDescriptionFile(string stXmlContent, string stFilename)
	{
		_stXmlContent = stXmlContent;
		_stFileName = stFilename;
	}
}
