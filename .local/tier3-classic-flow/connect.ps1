$ErrorActionPreference="Stop"
$ini=Get-Content -Raw Server-Files/game-server/server.ini
$settings=ConvertFrom-StringData (($ini -split '\[Database\]')[1].Split('[')[0].Replace('\','\\'))
$cs=New-Object System.Data.SqlClient.SqlConnectionStringBuilder
$cs['Data Source']='lpc:.\PTPRISTON'
$cs['Initial Catalog']='GameDB'
$cs['User ID']=$settings.User
$cs['Password']=$settings.Password
$cs['Encrypt']=$false
$cs['TrustServerCertificate']=$true
$db=New-Object System.Data.SqlClient.SqlConnection($cs.ConnectionString)
$db.Open()
function Invoke-QuestQuery([string]$query){
 $command=$db.CreateCommand()
 $command.CommandText=$query
 $dataset=New-Object System.Data.DataSet
 $adapter=New-Object System.Data.SqlClient.SqlDataAdapter($command)
 [void]$adapter.Fill($dataset)
 foreach($table in $dataset.Tables){$table.Rows}
}
