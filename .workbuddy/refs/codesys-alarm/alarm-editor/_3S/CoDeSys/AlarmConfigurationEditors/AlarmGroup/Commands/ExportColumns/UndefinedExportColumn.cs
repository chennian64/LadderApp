namespace _3S.CoDeSys.AlarmConfigurationEditors.AlarmGroup.Commands.ExportColumns;

internal sealed class UndefinedExportColumn : IExportColumn
{
	private string _stUndefinedColumnToken;

	public EExportColumns ColumnType => EExportColumns.Undefined;

	public string ColumnHeader => ColumnType.ToString();

	public object Data => _stUndefinedColumnToken;

	internal UndefinedExportColumn(string stUndefinedColumnToken)
	{
		_stUndefinedColumnToken = stUndefinedColumnToken;
	}
}
