using _3S.CoDeSys.Core.Components;
using _3S.CoDeSys.ProjectCompare;
using _3S.CoDeSys.RuntimeStorage;

namespace _3S.CoDeSys.AlarmConfigurationEditors.Compare.SnippetContext;

[TypeGuid("{7AD96629-A94C-4C8C-936F-F6A94EB3605B}")]
internal sealed class FileLimitDiffGenericSnippetContext : IFileLimitDiffGenericSnippetContext, IDiffGenericSnippetContext
{
	private IFileLimit _fileLimit;

	private IDiffGenericViewer _parentViewer;

	public IFileLimit FileLimit
	{
		get
		{
			return _fileLimit;
		}
		set
		{
			_fileLimit = value;
		}
	}

	public IDiffGenericViewer ParentViewer
	{
		get
		{
			return _parentViewer;
		}
		set
		{
			_parentViewer = value;
		}
	}
}
