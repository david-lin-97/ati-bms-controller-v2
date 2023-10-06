/**
 * Add gobals here
 */
var controllerId = null;
var totalCells = null;
var isDataRetrieved = false;


/**
 * Initialize functions here.
 */
$(document).ready(function(){
	hideResistanceParamDefault();
	if (sessionStorage.getItem("initDataSave")){
		isDataRetrieved = sessionStorage.getItem("initDataSave"); 	
	}	
	startCurrentReadingInterval();
	getHardwareSettingsInfo();	
	startCellDataReadingInterval();
	
	getUpdateStatus();				
});   

/**
 * Gets the hardware settings for displaying on the web page.
 */
function getHardwareSettingsInfo()
{
	$.getJSON('/hardwareSettingsInfo', function(data)
	{
		totalCells = data["tc"];		
		controllerId = data["ci"];	
	});		
	
	if (isDataRetrieved === false){
		setTimeout(function() {
		getInitialCalibrationOffset()},(totalCells+10)*1000);		
		
		setTimeout(function() {
			getCellsFwVersion() },(totalCells+1)*1000);
			
		sessionStorage.setItem("initDataSave",true);
	}		
}

/**
 * Gets the measured current readings from the current sensor.
 */
function getCurrentReadings()
{
	$.getJSON('/currentReading',function(data) {
		$("#measured_current_reading").text(data["current_reading"]+' A');
		$("#curren_baseline_low").text(data["baseline_low"]);
		$("#curren_baseline_high").text(data["baseline_high"]);		
	});	
}

function startCurrentReadingInterval()
{
	setInterval(getCurrentReadings, 5000);
}

/**
 * Retrieves the selected data options and restarts the controller module
 */
function calibrateCurrentSensor(event)
{
	if(!confirm('Continue calibrating current sensor?')){
		e.preventDefault();
	}
	
	calibration_status = "";
	
    var xhr = new XMLHttpRequest();
    var requestURL = "/calibrateCurrentSensor";
    xhr.open('GET', requestURL, false);
    xhr.send('current_sensor_calibration_status');	

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);							 
		
        if (response.current_sensor_calibration_status == 1) 
		{			
    		document.getElementById("calibrate_update_status").innerHTML = "!!! Current sensor calibration successful !!!";			
        } 
        else
		{			
			document.getElementById("calibrate_update_status").style.color = '#FF0000';
            document.getElementById("calibrate_update_status").innerHTML = "!!! Failed to calibrate current sensor !!!";
        }
    }
}

function startCellDataReadingInterval()
{
	getCellData();
	setInterval(getCellData, 5000);
}

function getCellData() {
  // Use $.getJSON() to retrieve the JSON data
  $.getJSON('/updateCellData', function (data) {
    //console.log(data);
    // Get a reference to the table body element
    const tableBodyCalib = document.getElementById('tableBodyCalib');

    // Loop through the data and create a row for each item
    data.forEach(item => {
    // Create a new table row element
    const row = document.getElementById('row-' + item.cell_id);

    // Check if the row exists
      if (row) {
      	// Get the table data elements for the cell, resistance, temperature, shunt status, and cell loop columns
        const colCell = row.cells[1];
        //const colCellTarget = row.cells[2];
		const colCellOffset = row.cells[3];
        const colResistance = row.cells[6];
        //const colResistanceTarget = row.cells[7];
		const colResistanceOffset = row.cells[8];
        const colTemperature = row.cells[11];
		//const colTemperatureTarget = row.cells[12];
		const colTemperatureOffset = row.cells[13];
        const colShuntStatus = row.cells[16];
        const colCellLoop = row.cells[17];
        const colPostResistance = row.cells[18];
		const colInitialResistance = row.cells[19];
        const colFwVer = row.cells[21];

        // Check if the cell, resistance, temperature, shunt status, or cell loop has changed
        if (colCell.textContent !== item.cell) {
            colCell.textContent = item.cell;          
        }         

		if (colCellOffset.textContent !== item.cell_offset) {
            colCellOffset.textContent = item.cell_offset;          
        } 
		
        if (colResistance.textContent !== item.resistance) {
            colResistance.textContent = item.resistance;          
	    }

		if (colResistanceOffset.textContent !== item.resistance_offset) {
            colResistanceOffset.textContent = item.resistance_offset;          
	    }
		
        if (colTemperature.textContent !== item.temperature) {
            colTemperature.textContent = item.temperature;         
	    }

        if (colTemperatureOffset.textContent !== item.temperature_offset) {
            colTemperatureOffset.textContent = item.temperature_offset;         
	    }
		
        if (colShuntStatus.textContent !== item.shunt_status) {   
            colShuntStatus.textContent = item.shunt_status;
	    
            if (colShuntStatus.textContent !== "INACTIVE") {
		 	    colShuntStatus.style.color = '#FF0000';			
		    } else {
			    colShuntStatus.style.color = '#1d3560';
		    }
        }

        if (colCellLoop.textContent !== item.cell_loop) {
            colCellLoop.textContent = item.cell_loop;

		    if (colCellLoop.textContent !== "INACTIVE") {
		  	    colCellLoop.style.color = '#FF0000';			
		    } else {
			    colCellLoop.style.color = '#0272B7';
		    }			
        }

		if (colPostResistance.textContent !== item.post_resistance){
			colPostResistance.textContent = item.post_resistance;
		}
		
		if (colInitialResistance.textContent !== item.initial_resistance){
			colInitialResistance.textContent = item.initial_resistance;
		}
		

		if (colFwVer.textContent !== item.fw_ver) {
            colFwVer.textContent = item.fw_ver;          
        }        

      // If the row does not exist yet.
      } else {
        // Create a new row for the item and append it to the table
        const newRow = tableBodyCalib.insertRow();
        newRow.id = 'row-' + item.cell_id;

        // Create the table data elements for the cell ID, cell, resistance, temperature, shunt status, and cell loop columns
        const colCellId = newRow.insertCell();
        colCellId.textContent = item.cell_id;

        const colCell = newRow.insertCell();
        colCell.textContent = item.cell;

        const colCellTarget = newRow.insertCell();
		var inputVct = document.createElement('input');
		inputVct.size = 10;
		colCellTarget.appendChild(inputVct);

		const colCellOffset = newRow.insertCell();
        colCellOffset.textContent = item.cell_offset;

		const colVoltCalibrate = newRow.insertCell();
		var buttonVcal = document.createElement('button');
		buttonVcal.setAttribute('type', 'button');
		buttonVcal.innerHTML = "calibrate";
		colVoltCalibrate.appendChild(buttonVcal);
				
		var createClickHandlerVcal = function(){
			return function(){
				//calibrateOffset(38,item.cell_id,inputVct.innerText);
				calibrateOffset(38,item.cell_id,inputVct.value);				
			};
		};
				
		buttonVcal.onclick = createClickHandlerVcal();


		const colVoltCalibReset = newRow.insertCell();
		var buttonVcr = document.createElement('button');
		buttonVcr.setAttribute('type', 'button');
		buttonVcr.innerHTML = "clear offset";
		colVoltCalibReset.appendChild(buttonVcr);
				
		var createClickHandlerVcr = function(){
			return function(){
				resetCalibOffset(38,item.cell_id);				
			};
		};
				
		buttonVcr.onclick = createClickHandlerVcr();

        
//------------------------------------------------------------------//

        const colResistance = newRow.insertCell();
        colResistance.textContent = item.resistance;

		const colResistanceTarget = newRow.insertCell();
		var inputRct = document.createElement('input');
		inputRct.size = 10;
		colResistanceTarget.appendChild(inputRct);	

        const colResistanceOffset = newRow.insertCell();
        colResistanceOffset.textContent = item.resistance_offset;

		const colResCalibrate = newRow.insertCell();
		var buttonRcal = document.createElement('button');
		buttonRcal.setAttribute('type', 'button');
		buttonRcal.innerHTML = "calibrate";
		colResCalibrate.appendChild(buttonRcal);
				
		var createClickHandlerRcal = function(){
			return function(){
				calibrateOffset(40,item.cell_id, inputRct.value);		
			};
		};
				
		buttonRcal.onclick = createClickHandlerRcal();


        const colResCalibReset = newRow.insertCell();
		var buttonRcr = document.createElement('button');
		buttonRcr.setAttribute('type', 'button');
		buttonRcr.innerHTML = "clear offset";
		colResCalibReset.appendChild(buttonRcr);
				
		var createClickHandlerRcr = function(){
			return function(){
				resetCalibOffset(40,item.cell_id);		
			};
		};
				
		buttonRcr.onclick = createClickHandlerRcr();


//------------------------------------------------------------------//

        const colTemperature = newRow.insertCell();
        colTemperature.textContent = item.temperature;

		const colTemperatureTarget = newRow.insertCell();
		var inputTct = document.createElement('input');
		inputTct.size = 10;
		colTemperatureTarget.appendChild(inputTct);	

        const colTemperatureOffset = newRow.insertCell();
        colTemperatureOffset.textContent = item.temperature_offset;

		const colTempCalibrate = newRow.insertCell();
		var buttonTcal = document.createElement('button');
		buttonTcal.setAttribute('type', 'button');
		buttonTcal.innerHTML = "calibrate";
		colTempCalibrate.appendChild(buttonTcal);
				
		var createClickHandlerTcal = function(){
			return function(){
				calibrateOffset(39,item.cell_id, inputTct.value);				
			};
		};
				
		buttonTcal.onclick = createClickHandlerTcal();


		const colTempCalibReset = newRow.insertCell();
		var buttonTcr = document.createElement('button');
		buttonTcr.setAttribute('type', 'button');
		buttonTcr.innerHTML = "clear offset";
		colTempCalibReset.appendChild(buttonTcr);
				
		var createClickHandlerTcr = function(){
			return function(){
				resetCalibOffset(39,item.cell_id);				
			};
		};
				
		buttonTcr.onclick = createClickHandlerTcr();


//------------------------------------------------------------------//

        const colShuntStatus = newRow.insertCell();
        colShuntStatus.textContent = item.shunt_status;
        if (colShuntStatus.textContent !== "INACTIVE") {
		  	colShuntStatus.style.color = '#FF0000';			
		} else {
			colShuntStatus.style.color = '#0272B7';
		}

        const colCellLoop = newRow.insertCell();
        colCellLoop.textContent = item.cell_loop;
        if (colCellLoop.textContent !== "INACTIVE") {
		  	colCellLoop.style.color = '#FF0000';			
		  } else {
			colCellLoop.style.color = '#0272B7';
		}
		
		const colPostResistance = newRow.insertCell();
        colPostResistance.textContent = item.post_resistance;		
		
		const colInitialResistance = newRow.insertCell();
        colInitialResistance.textContent = item.initial_resistance;		
		
		
		const colReset = newRow.insertCell();
		var button = document.createElement('button');
		button.setAttribute('type', 'button');
		button.innerHTML = "Reset";
		colReset.appendChild(button);
				
		var createClickHandler = function(){
			return function(){
				resetCell(item.cell_id);				
			};
		};
		
		//colReset.onclick = createClickHandler();
		button.onclick = createClickHandler();
		
		
		const colFwVer = newRow.insertCell();
        colFwVer.textContent = item.fw_ver;			
											
      }
    });
  })
    .fail(function (error) {
      console.error(error);
    });
}


function resetCell(id)
{	
	if(!confirm('Resetting cell id:'+id+' ?')){
		e.preventDefault();
	}
	console.log('Resetting cell id:'+id);
	$.ajax({
	url: '/api?command=rst&param1='+controllerId+'&param2='+id,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function resetCalibOffset(config, id)
{	
	console.log('reset calibration offset of config '+config+' with cell id: '+id);	
	$.ajax({
	url: '/api?command=ccl&param1='+controllerId+'&param2='+id+'&param3='+config,
	dataType: 'json',
	method: 'POST',
	cache: false,		
	data: {'timestamp': Date.now()}
	});	
}

function resetCells()
{
	if(!confirm('Resetting all cells?')){
		e.preventDefault();
	}		
	$.ajax({
		url: '/api?command=rst&param1='+controllerId+'&param2=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
}

function calibrateOffset(config, id, value)
{
	if (value == ""){
		alert("Target value should not be empty!");
	}else{
		console.log('Calibration offset of config '+config+' with cell id: '+id+' value: '+value);	
		
		$.ajax({
		url: '/api?command=cal&param1='+controllerId+'&param2='+id+'&param3='+config+'&param4='+value,
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
		});
	}	
	
}

function getInitialCalibrationOffset()
{
	 		
	$.ajax({
		url: '/api?command=cal&param1='+controllerId+'&param2=0&param3=0&param4=0',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});
		
}

function getCellsFwVersion()
{
			
	$.ajax({
		url: '/api?command=ver&param1='+controllerId+'&param2=1',
		dataType: 'json',
		method: 'POST',
		cache: false,		
		data: {'timestamp': Date.now()}
	});	
	
	//setTimeout(function() {
		//window.location.reload()},(totalCells+1)*1000);	
}

/**
 * Shows / Hide the static ip, subnet mask and gateway
 */
function showManualSetup(checked)
{
		if (checked === true){
			$("#cell_id").fadeIn();
			$("#resistanceValue_id").fadeIn();
			//$("#gateway_id").fadeIn();
		} else {
			$("#cell_id").fadeOut();
			$("#resistanceValue_id").fadeOut();
			//$("#gateway_id").fadeOut();
		}
}

function hideResistanceParamDefault()
{
	$("#cell_id").fadeOut();
	$("#resistanceValue_id").fadeOut();	
}

function updateResistance()
{
	var checkbox = document.getElementById("ResistanceCheckbox_id");
	var cellId = document.getElementById("cell_id").value;
	var configType = document.getElementById("resistanceType_id").value;
	var resistnaceValue = document.getElementById("resistanceValue_id").value;
	var configTypeString;
	console.log("cellId: "+cellId+" configType: "+configType+" resistnaceValue: "+resistnaceValue);
	if (configType == 42){
		configTypeString = 'post';
	}else if (configType == 43){
		configTypeString = 'initial';
	}
		
	
	if (checkbox.checked){	    	

		if(!confirm('This will update '+configTypeString+' resistance of cell id: '+cellId+'.\n Proceed?')){
				e.preventDefault();
		}
		
		$.ajax({
			url: '/api?command=cal&param1='+controllerId+'&param2='+cellId+'&param3='+configType+'&param4='+resistnaceValue,
			dataType: 'json',
			method: 'POST',
			cache: false,		
			data: {'timestamp': Date.now()}
		});
	}else{		
		
		if(!confirm('This will update '+configTypeString+' resistance of ALL cell modules.\n Proceed?')){
			e.preventDefault();
		}
		
		$.ajax({
			url: '/api?command=cal&param1='+controllerId+'&param2='+0+'&param3='+configType+'&param4='+0,
			dataType: 'json',
			method: 'POST',
			cache: false,		
			data: {'timestamp': Date.now()}
		});
	}		
}

/**
 * Gets file name and size for display on the web page.
 */        
function getFileInfo() 
{
    var x = document.getElementById("selected_file");
    var file = x.files[0];

    document.getElementById("file_info").innerHTML = "<h4>File: " + file.name + "<br>" + "Size: " + file.size + " bytes</h4>";
}

/**
 * Handles the firmware update.
 */
function updateFirmware() 
{
    // Form Data
    var formData = new FormData();
    var fileSelect = document.getElementById("selected_file");
    
    if (fileSelect.files && fileSelect.files.length == 1) 
	{
        var file = fileSelect.files[0];
        formData.set("file", file, file.name);
        document.getElementById("ota_update_status").innerHTML = "Uploading " + file.name + ", Firmware Update in Progress...";

        // Http Request
        var request = new XMLHttpRequest();

        request.upload.addEventListener("progress", updateProgress);
        request.open('POST', "/OTAupdate");
        request.responseType = "blob";
        request.send(formData);
    } 
	else 
	{
        window.alert('Select A File First')
    }
}

/**
 * Progress on transfers from the server to the client (downloads).
 */
function updateProgress(oEvent) 
{
    if (oEvent.lengthComputable) 
	{
        getUpdateStatus();
    } 
	else 
	{
        window.alert('total size is unknown')
    }
}

/**
 * Posts the firmware udpate status.
 */
function getUpdateStatus() 
{
    var xhr = new XMLHttpRequest();
    var requestURL = "/OTAstatus";
    xhr.open('POST', requestURL, false);
    xhr.send('ota_update_status');

    if (xhr.readyState == 4 && xhr.status == 200) 
	{		
        var response = JSON.parse(xhr.responseText);
						
	 	document.getElementById("latest_firmware").innerHTML = response.firware_ver + " Build date:" + response.compile_date

		// If flashing was complete it will return a 1, else -1
		// A return of 0 is just for information on the Latest Firmware request
        if (response.ota_update_status == 1) 
		{
    		// Set the countdown timer time
            seconds = 5;
            // Start the countdown timer
            otaRebootTimer();
        } 
        else if (response.ota_update_status == -1)
		{
            document.getElementById("ota_update_status").innerHTML = "!!! Upload Error !!!";
        }
    }
}

/**
 * Displays the reboot countdown.
 */
function otaRebootTimer() 
{	
    document.getElementById("ota_update_status").innerHTML = "OTA Firmware Update Complete. This page will close shortly, Rebooting in: " + seconds;

    if (--seconds == 0) 
	{
        clearTimeout(otaTimerVar);
        window.location.reload();
    } 
	else 
	{
        otaTimerVar = setTimeout(otaRebootTimer, 1000);
    }
}


